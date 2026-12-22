#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Validate the private DMA result for the supported command-3 profile.
 * The original writeback preserves the five other header words. */
static inline bool ta_audio_gp_load_writeback_matches(
    const uint8_t request[24], const uint8_t result[24])
{
    static const uint8_t pending_command[4] = {3, 0, 0, 0};
    static const uint8_t cleared_command[4] = {0};
    return !memcmp(request + 16, pending_command, sizeof(pending_command)) &&
           !memcmp(result + 16, cleared_command, sizeof(cleared_command)) &&
           !memcmp(request, result, 16) &&
           !memcmp(request + 20, result + 20, 4);
}

/* The caller supplies the verified destination and holds its lifetime and
 * synchronization across validation and any subsequent publication. */
static inline bool ta_audio_gp_load_can_publish(
    const uint8_t *current, const uint8_t *request, size_t length, const uint8_t result[24])
{
    return current && request && result && length == 0x2d78 &&
           !memcmp(current, request, length) &&
           ta_audio_gp_load_writeback_matches(request, result);
}
