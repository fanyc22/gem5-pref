/*
 * Copyright (c) 2026
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met: redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer;
 * redistributions in binary form must reproduce the above copyright
 * notice, this list of conditions and the following disclaimer in the
 * documentation and/or other materials provided with the distribution;
 * neither the name of the copyright holders nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES INCLUDING, BUT NOT LIMITED
 * TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "mem/cache/replacement_policies/ucva_rp.hh"

#include <algorithm>
#include <cassert>
#include <limits>
#include <memory>

#include "base/logging.hh"
#include "mem/cache/cache_blk.hh"
#include "params/UCVARP.hh"

namespace gem5
{

namespace replacement_policy
{

UCVA::UCVA(const Params &p)
  : BRRIP(p),
    demandInsertRRPV(p.demand_insert_rrpv),
    prefetchInsertRRPV(p.prefetch_insert_rrpv),
    demandTouchRRPV(p.demand_touch_rrpv),
    prefetchTouchRRPV(p.prefetch_touch_rrpv),
    rrpvWeight(p.rrpv_weight),
    unusedPrefetchEvictBias(p.unused_prefetch_evict_bias),
    usedLineProtectBias(p.used_line_protect_bias),
    demandFillProtectBias(p.demand_fill_protect_bias)
{
    fatal_if(rrpvWeight <= 0, "UCVA rrpv_weight must be positive.\n");
}

unsigned
UCVA::maxRRPV() const
{
    return (1U << numRRPVBits) - 1;
}

unsigned
UCVA::clampRRPV(unsigned value) const
{
    return std::min(value, maxRRPV());
}

void
UCVA::setRRPV(const std::shared_ptr<UCVAReplData>& data,
              unsigned value) const
{
    const unsigned target = clampRRPV(value);
    const unsigned max_value = maxRRPV();

    data->rrpv.saturate();
    if (target < max_value) {
        data->rrpv -= max_value - target;
    }
}

bool
UCVA::isHardwarePrefetch(const PacketPtr pkt) const
{
    return pkt && pkt->cmd.isHWPrefetch();
}

int
UCVA::victimPriority(const ReplaceableEntry *entry) const
{
    const auto data = std::static_pointer_cast<UCVAReplData>(
        entry->replacementData);

    if (!data->valid) {
        return std::numeric_limits<int>::max();
    }

    int priority = static_cast<int>(data->rrpv) * rrpvWeight;
    const auto *blk = dynamic_cast<const CacheBlk*>(entry);
    if (!blk || !blk->isValid()) {
        return priority;
    }

    if (blk->ucvaSourceClass() == CacheBlk::UcvaHardwarePrefetchFill &&
        !blk->ucvaDemandTouched()) {
        priority += unusedPrefetchEvictBias;
    }

    if (blk->ucvaDemandTouched()) {
        priority -= usedLineProtectBias;
    } else if (blk->ucvaSourceClass() == CacheBlk::UcvaDemandFill) {
        priority -= demandFillProtectBias;
    }

    return priority;
}

void
UCVA::invalidate(const std::shared_ptr<ReplacementData>& replacement_data)
{
    BRRIP::invalidate(replacement_data);
}

void
UCVA::touch(const std::shared_ptr<ReplacementData>& replacement_data,
            const PacketPtr pkt)
{
    auto data = std::static_pointer_cast<UCVAReplData>(replacement_data);
    setRRPV(data, isHardwarePrefetch(pkt) ? prefetchTouchRRPV :
        demandTouchRRPV);
}

void
UCVA::touch(const std::shared_ptr<ReplacementData>& replacement_data) const
{
    auto data = std::static_pointer_cast<UCVAReplData>(replacement_data);
    setRRPV(data, demandTouchRRPV);
}

void
UCVA::reset(const std::shared_ptr<ReplacementData>& replacement_data,
            const PacketPtr pkt)
{
    auto data = std::static_pointer_cast<UCVAReplData>(replacement_data);
    setRRPV(data, isHardwarePrefetch(pkt) ? prefetchInsertRRPV :
        demandInsertRRPV);
    data->valid = true;
}

void
UCVA::reset(const std::shared_ptr<ReplacementData>& replacement_data) const
{
    auto data = std::static_pointer_cast<UCVAReplData>(replacement_data);
    setRRPV(data, demandInsertRRPV);
    data->valid = true;
}

ReplaceableEntry*
UCVA::getVictim(const ReplacementCandidates& candidates) const
{
    assert(candidates.size() > 0);

    ReplaceableEntry *victim = candidates[0];
    int victim_priority = victimPriority(victim);

    for (const auto& candidate : candidates) {
        const auto data = std::static_pointer_cast<UCVAReplData>(
            candidate->replacementData);
        if (!data->valid) {
            return candidate;
        }

        const int candidate_priority = victimPriority(candidate);
        if (candidate_priority > victim_priority) {
            victim = candidate;
            victim_priority = candidate_priority;
        }
    }

    auto victim_data = std::static_pointer_cast<UCVAReplData>(
        victim->replacementData);
    const int diff = victim_data->rrpv.saturate();
    if (diff > 0) {
        for (const auto& candidate : candidates) {
            std::static_pointer_cast<UCVAReplData>(
                candidate->replacementData)->rrpv += diff;
        }
    }

    return victim;
}

std::shared_ptr<ReplacementData>
UCVA::instantiateEntry()
{
    return std::shared_ptr<ReplacementData>(new UCVAReplData(numRRPVBits));
}

} // namespace replacement_policy
} // namespace gem5
