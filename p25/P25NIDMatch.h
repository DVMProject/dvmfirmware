// SPDX-License-Identifier: GPL-2.0-only
/*
 * Digital Voice Modem - Modem Firmware
 * GPLv2 Open Source. Use is subject to license terms.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 *  Copyright (C) 2026 Scott Mogul
 * 
 */
/**
 * @file P25NIDMatch.h
 * @ingroup p25_mfw
 *
 * Error-correcting P25 NID check. The NID is a BCH(63,16,23) codeword (12-bit NAC, 4-bit DUID, 47 parity
 * bits) plus one parity bit; any two codewords differ in at least 23 bits, so a received NID within 11 bits
 * of a codeword decodes to it unambiguously. Since the modem knows its NAC, it only has to measure the
 * distance to the 16 codewords that carry that NAC.
 */
#if !defined(__P25_NID_MATCH_H__)
#define __P25_NID_MATCH_H__

#include <stdint.h>

namespace p25
{
    // ---------------------------------------------------------------------------
    //  Constants
    // ---------------------------------------------------------------------------

    const uint8_t   P25_NID_RX_LENGTH_SYMBOLS = 33U;                            //!< Received NID length in symbols.
    const uint8_t   P25_NID_RX_LENGTH_BITS = P25_NID_RX_LENGTH_SYMBOLS * 2U;
    const uint8_t   P25_NID_RX_LENGTH_BYTES = 9U;
    const uint8_t   P25_NID_RX_SS_START = 22U;                                  //!< Position of the status symbol in the received NID.
    const uint8_t   P25_NID_MAX_ERRS = 11U;                                     //!< Maximum correctable bit errors.

    /**
     * @brief Codeword of each of the 16 information bits (NAC MSB first, then DUID); codeword bit 0 is held
     *  in bit 63, codeword bit 62 in bit 1. Generated with dvmhost's edac::BCH::encode().
     */
    static const uint64_t P25_NID_BCH_ROWS[16U] = {
        0x8000CD930BDD3B2AULL, 0x4000AB5A8E33A6BEULL, 0x2000983E4CC4E874ULL, 0x10004C1F2662743AULL,
        0x0800EB9C98EC0136ULL, 0x0400B85D47AB3BB0ULL, 0x02005C2EA3D59DD8ULL, 0x01002E1751EACEECULL,
        0x0080170BA8F56776ULL, 0x0040C616DFA78890ULL, 0x0020630B6FD3C448ULL, 0x00103185B7E9E224ULL,
        0x000818C2DBF4F112ULL, 0x0004C1F2662743A2ULL, 0x0002AD6A38CE9AFAULL, 0x00019B2617BA7656ULL
    };

    // ---------------------------------------------------------------------------
    //  Global Functions
    // ---------------------------------------------------------------------------

    /** 
     * @brief Returns the BCH(63,16,23) codeword of the 16 NID information bits. 
     * @param info 16 NID information bits, NAC MSB first followed by DUID.
     * @returns uint64_t BCH(63,16,23) codeword with codeword bit 0 in bit 63 and codeword bit 62 in bit 1.
     */
    inline uint64_t nidCodeword(uint16_t info)
    {
        uint64_t cw = 0U;
        for (uint8_t i = 0U; i < 16U; i++) {
            if ((info & (0x8000U >> i)) != 0U)
                cw ^= P25_NID_BCH_ROWS[i];
        }

        return cw;
    }

    /**
     * @brief Finds the DUID of a received NID sent with the given NAC.
     * @param nid Received NID bits, MSB first: NID bits 0 - 21, the status symbol, NID bits 22 - 63.
     * @param nac NAC the NID must carry.
     * @param[out] duid DUID of the nearest codeword.
     * @param[out] errs Bits that differ from the nearest codeword.
     * @returns bool True, if the NID is within 11 bits of a codeword carrying the NAC.
     */
    inline bool nidMatch(const uint8_t* nid, uint16_t nac, uint8_t& duid, uint8_t& errs)
    {
        // gather the 63 codeword bits, skipping the status symbol; codeword bit 0 lands in bit 63
        uint64_t rx = 0U;
        for (uint8_t i = 0U; i < 65U; i++) {
            if (i == P25_NID_RX_SS_START || i == (P25_NID_RX_SS_START + 1U))
                continue;
            rx = (rx << 1) | ((nid[i >> 3] >> (7U - (i & 7U))) & 0x01U);
        }
        rx <<= 1;

        uint64_t nacRx = rx ^ nidCodeword((uint16_t)((nac & 0xFFFU) << 4));

        errs = 64U;
        for (uint8_t d = 0U; d < 16U; d++) {
            uint64_t diff = nacRx;
            for (uint8_t i = 0U; i < 4U; i++) {
                if ((d & (0x08U >> i)) != 0U)
                    diff ^= P25_NID_BCH_ROWS[12U + i];
            }

            uint8_t n = 0U;
            while (diff != 0U && n <= P25_NID_MAX_ERRS) {
                diff &= diff - 1U;
                n++;
            }

            if (n < errs) {
                errs = n;
                duid = d;
            }
        }

        return errs <= P25_NID_MAX_ERRS;
    }
} // namespace p25

#endif // __P25_NID_MATCH_H__
