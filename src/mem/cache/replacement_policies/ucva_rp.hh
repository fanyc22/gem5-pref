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

#ifndef __MEM_CACHE_REPLACEMENT_POLICIES_UCVA_RP_HH__
#define __MEM_CACHE_REPLACEMENT_POLICIES_UCVA_RP_HH__

#include "mem/cache/replacement_policies/brrip_rp.hh"

namespace gem5
{

struct UCVARPParams;

namespace replacement_policy
{

/**
 * Replacement-only UCVA approximation.
 *
 * This policy deliberately stays within replacement.  It uses RRIP-style age
 * state plus cache-line provenance already maintained by the UCVA
 * instrumentation path: unused hardware prefetches are cheaper victims, while
 * demand-touched lines are more expensive victims.
 */
class UCVA : public BRRIP
{
  protected:
    struct UCVAReplData : BRRIPReplData
    {
        UCVAReplData(const int num_bits) : BRRIPReplData(num_bits) {}
    };

    const unsigned demandInsertRRPV;
    const unsigned prefetchInsertRRPV;
    const unsigned demandTouchRRPV;
    const unsigned prefetchTouchRRPV;
    const int rrpvWeight;
    const int unusedPrefetchEvictBias;
    const int usedLineProtectBias;
    const int demandFillProtectBias;

    unsigned maxRRPV() const;
    unsigned clampRRPV(unsigned value) const;
    void setRRPV(const std::shared_ptr<UCVAReplData>& data,
                 unsigned value) const;
    bool isHardwarePrefetch(const PacketPtr pkt) const;
    int victimPriority(const ReplaceableEntry *entry) const;

  public:
    typedef UCVARPParams Params;
    UCVA(const Params &p);
    ~UCVA() = default;

    void invalidate(const std::shared_ptr<ReplacementData>& replacement_data)
        override;

    void touch(const std::shared_ptr<ReplacementData>& replacement_data,
               const PacketPtr pkt) override;
    void touch(const std::shared_ptr<ReplacementData>& replacement_data) const
        override;

    void reset(const std::shared_ptr<ReplacementData>& replacement_data,
               const PacketPtr pkt) override;
    void reset(const std::shared_ptr<ReplacementData>& replacement_data) const
        override;

    ReplaceableEntry* getVictim(
        const ReplacementCandidates& candidates) const override;

    std::shared_ptr<ReplacementData> instantiateEntry() override;
};

} // namespace replacement_policy
} // namespace gem5

#endif // __MEM_CACHE_REPLACEMENT_POLICIES_UCVA_RP_HH__
