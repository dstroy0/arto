// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_host_device.c: a device that the host plays, in place of entry_no_device.c, for entry_batch_check. Its jobs
// lift, lower and seal through the calls of the host. The batches of the crystal's bridges then run with no GPU, and
// each crystal must equal the crystal that arto itself writes.
//
// A slot of an encode gives each floor back as one that passed its room. The coder then codes the floor again on
// the host, from the values of the slot.
//
// The slot also writes those values to a file of the folder that
// ENTRY_DEVICE_FLOORS names. The name of the file comes from the model of the coder after the head of the plane. An
// encode and its decode reach the same model there. A slot of a decode reads its values from that file, and answers
// that the device lacks the room where there is none. ENTRY_DEVICE_ROOM bounds the bytes that the device says it has
#include "codecs/kcr/compression.h"
#include "codecs/kcr/kcr_strip.h"
#include "codecs/obsignatio/obsignatio_internal.h"
#include "codecs/tower/tower_device.h"
#include "compute/entry/entry_crystal.h"
#include "file_defs/kcr/tower_format.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define HOST_DEVICE_PATH 1024u

// one slot: the values of its plane, a cell of the persistent tier as the cells of a device's slot are
typedef struct
{
    int *values;
    unsigned long long count;
} HostDeviceSlot;

static unsigned long long s_room_read;
static unsigned long long s_room = ~0ULL;

int entry_on_device(void)
{
    return 1;
}

CompressionFloorsJob entry_compression_floors(void)
{
    return 0;
}

int entry_device_room(unsigned long long bytes)
{
    if (s_room_read == 0ULL)
    {
        char text[24];
        const unsigned long long length = platform_environment("ENTRY_DEVICE_ROOM", text, sizeof(text));
        s_room = (length != 0ULL) ? 0ULL : ~0ULL;
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            s_room = (s_room * 10ULL) + (unsigned long long)(text[at] - '0');
        }
        s_room_read = 1ULL;
    }
    return bytes <= s_room;
}

unsigned long long entry_memory_budget(unsigned long long memory)
{
    return memory;
}

static int *host_device_scratch(const unsigned long long extent[4])
{
    return (int *)platform_cell_taken(tower_host_scratch_ints(extent) * sizeof(int), platform_place_g_program_owner,
                                      PLATFORM_TIER_TEMPORARY);
}

long tower_lift_job(const TowerLiftJobRequest *request)
{
    const unsigned long long count = entry_lanes(request->extent);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        request->coefficients[at] = (request->values != 0) ? request->values[at] : (int)request->lanes[at];
    }
    int *const scratch = host_device_scratch(request->extent);
    const int ok = ENGINE_CHECK(
        (scratch != 0) && (tower_host_lift(request->extent, request->coefficients, scratch, request->floors) == 0L),
        request, request->error, ENGINE_ERROR_RESOURCE);
    platform_cell_released(scratch, platform_place_g_program_owner);
    return ok ? 0L : ENGINE_ERROR;
}

long tower_lower_job(const TowerLowerJobRequest *request)
{
    const unsigned long long count = entry_lanes(request->extent);
    int *const values =
        (int *)platform_cell_taken(count * sizeof(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const scratch = host_device_scratch(request->extent);
    int ok = (values != 0) && (scratch != 0);
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        values[at] = request->coefficients[at];
    }
    ok = ok && (tower_host_lower(request->extent, values, scratch) == 0L);
    unsigned long long differ = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < count); at += 1ULL)
    {
        ok = (values[at] >= 0) && (values[at] <= 65535);
        request->rebuilt[at] = (unsigned short)values[at];
        differ += ((request->lanes != 0) && (request->lanes[at] != request->rebuilt[at])) ? 1ULL : 0ULL;
    }
    if (ok && (request->mismatches != 0))
    {
        *request->mismatches = differ;
    }
    platform_cell_released(scratch, platform_place_g_program_owner);
    platform_cell_released(values, platform_place_g_program_owner);
    return ENGINE_CHECK(ok, request, request->error, ENGINE_ERROR_RESOURCE) ? 0L : ENGINE_ERROR;
}

long obsignatio_lanes_job(const ObsignatioLanesJobRequest *request)
{
    return obsignatio_host_lanes(request);
}

long obsignatio_bits_job(const ObsignatioBitsJobRequest *request)
{
    return obsignatio_host_bits(request);
}

// the path of the file that keeps the values of the plane, by the model that the head left. 0 where the run names no
// folder
static unsigned long long host_device_path(const KcrFloorsJobRequest *request, char path[HOST_DEVICE_PATH])
{
    unsigned long long length = platform_environment("ENTRY_DEVICE_FLOORS", path, HOST_DEVICE_PATH - 20u);
    if (length == 0ULL)
    {
        return 0ULL;
    }
    unsigned long long key = 0xCBF29CE484222325ULL;
    const unsigned char *const model = (const unsigned char *)request->shared;
    for (unsigned long long at = 0ULL; at < sizeof(KcrModel); at += 1ULL)
    {
        key = (key ^ model[at]) * 0x100000001B3ULL;
    }
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        key = (key ^ request->plane[axis]) * 0x100000001B3ULL;
    }
    path[length] = '/';
    for (unsigned int digit = 0u; digit < 16u; digit += 1u)
    {
        path[length + 1ULL + digit] = "0123456789abcdef"[(key >> (4u * digit)) & 15u];
    }
    path[length + 17ULL] = '\0';
    return length + 17ULL;
}

static int host_device_filled(const KcrFloorsJobRequest *request, void *slot)
{
    HostDeviceSlot *const own = (HostDeviceSlot *)slot;
    own->values = 0;
    own->count = entry_lanes(request->plane);
    const unsigned long long bytes = own->count * sizeof(int);
    char path[HOST_DEVICE_PATH];
    const int kept = host_device_path(request, path) != 0ULL;
    unsigned long long held = 0ULL;
    if ((request->role != KCR_ROLE_ENCODE) && (!kept || !platform_file_size(path, &held) || (held != bytes)))
    {
        return 2;
    }
    own->values = (int *)platform_cell_taken(bytes, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (own->values == 0)
    {
        return 2;
    }
    if (request->role != KCR_ROLE_ENCODE)
    {
        unsigned long long got = 0ULL;
        return platform_file_read_uncached(path, 0ULL, own->values, bytes, &got) && (got == bytes);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = own->values, .src = request->values, .bytes = bytes);
    return !kept || platform_file_written(path, own->values, bytes);
}

static int host_device_ran(void *const *slots, unsigned int count)
{
    (void)slots;
    (void)count;
    return 1;
}

static int host_device_emptied(const KcrFloorsJobRequest *request, void *slot)
{
    const HostDeviceSlot *const own = (const HostDeviceSlot *)slot;
    if (request->role != KCR_ROLE_ENCODE)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->values, .src = own->values,
                   .bytes = own->count * sizeof(int));
        return 1;
    }
    for (unsigned int strip = 0u; strip < request->strip_count; strip += 1u)
    {
        request->segment_length[strip] = 0ULL;
        request->segment_overflow[strip] = 1;
    }
    return 1;
}

static int host_device_values(void *slot, int *values, unsigned long long count)
{
    const HostDeviceSlot *const own = (const HostDeviceSlot *)slot;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = values, .src = own->values, .bytes = count * sizeof(int));
    return count == own->count;
}

static void host_device_given(void *slot)
{
    HostDeviceSlot *const own = (HostDeviceSlot *)slot;
    platform_cell_released(own->values, platform_place_g_program_owner);
    own->values = 0;
}

const CompressionFloorsSlots *entry_compression_slots(void)
{
    static const CompressionFloorsSlots slots = {host_device_filled, host_device_ran,   host_device_emptied,
                                                 host_device_values, host_device_given, sizeof(HostDeviceSlot)};
    return &slots;
}
