// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_change.c: the changes of a shard's parent (entry_change.h). The file holds their form in the shard and their
// signa, and it puts each of them into the files of the parent
#include "entry_change.h"
#include "codecs/obsignatio/obsignatio_internal.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the bytes of a change's part past its own bytes: the words before them and the signum after them
#define ENTRY_CHANGE_ROOM (ENTRY_CHANGE_HEAD_BYTES + ENGINE_SIGNUM_BYTES)

// the hash of `count` bytes. 1, or 0 with the error set
static int entry_change_hashed(const unsigned char *bytes, unsigned long long count, unsigned char *out,
                               EngineError *error)
{
    const ObsignatioSignumRequest request = {.bytes = bytes,
                                             .count = count,
                                             .key = EMBED_NULL,
                                             .mode = OBSIGNATIO_MODE_HASH,
                                             .out = out,
                                             .out_bytes = ENGINE_SIGNUM_BYTES,
                                             .error = error};
    return obsignatio_host_signum(&request) == 0L;
}

int entry_parts_read(const char *shard, EntryParts *parts, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = parts, .bytes = EMBED_SIZEOF(*parts), .val = 0);
    unsigned long long count = 0ULL;
    int ok = krep_shard_indexed(shard, &parts->parent, EMBED_NULL, 0ULL, &count, error) != 0;
    // the caller gives the parts back before its call ends: a cell of the temporary tier
    parts->parts = ok ? (KrepShardPart *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(KrepShardPart),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
                      : EMBED_NULL;
    ok = ok && ENGINE_CHECK(parts->parts != EMBED_NULL, &parts->parts, error, ENGINE_ERROR_RESOURCE) &&
         (krep_shard_indexed(shard, EMBED_NULL, parts->parts, count, &parts->count, error) != 0) &&
         ENGINE_CHECK(parts->count == count, &parts->count, error, ENGINE_ERROR_LOGIC);
    while (ok && (parts->set < count) && (parts->parts[parts->set].kind == KSH_PART_CRYSTAL))
    {
        parts->set += 1ULL;
    }
    ok = ok && ENGINE_CHECK((parts->set < count) && (parts->parts[parts->set].kind == KSH_PART_CONSTRUCTION),
                            &parts->set, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long part = parts->set + 1ULL; ok && (part < count); part += 1ULL)
    {
        ok = ENGINE_CHECK(parts->parts[part].kind == KSH_PART_CHANGE, &parts->parts[part], error, ENGINE_ERROR_LOGIC);
    }
    if (ok == 0)
    {
        entry_parts_given(parts);
    }
    return ok;
}

void entry_parts_given(EntryParts *parts)
{
    platform_cell_released(parts->parts, platform_place_g_program_owner);
    parts->parts = EMBED_NULL;
}

// the bytes of one part in a cell of the temporary tier, or EMBED_NULL with the error set
static unsigned char *entry_part_taken(const char *shard, const KrepShardPart *part, EngineError *error)
{
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (embed_word)part->count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (ENGINE_CHECK(bytes != EMBED_NULL, &bytes, error, ENGINE_ERROR_RESOURCE) &&
        (krep_shard_part_read(shard, part, bytes, error) != 0))
    {
        return bytes;
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    return EMBED_NULL;
}

int entry_parts_side(const char *shard, const EntryParts *parts, EngineSideBytes *side, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
    unsigned char *const bytes = entry_part_taken(shard, &parts->parts[parts->set], error);
    KrepFileRead set = {.bytes = bytes, .size = parts->parts[parts->set].count};
    unsigned long long leaves = 0ULL;
    const int ok = (bytes != EMBED_NULL) && (krep_construction_counted(&set, &leaves, error) != 0) &&
                   (krep_construction_parse(&set, leaves, side, error) != 0);
    platform_cell_released(bytes, platform_place_g_program_owner);
    return ok;
}

// the words of a change from its part of `bytes` bytes. 1, or 0 with the error set where they do not agree with the
// part
static int entry_change_read(const unsigned char *part, unsigned long long bytes, EntryChange *change,
                             EngineError *error)
{
    unsigned long long words[ENTRY_CHANGE_WORDS] = {0ULL, 0ULL, 0ULL, 0ULL};
    if (!ENGINE_CHECK(bytes >= ENTRY_CHANGE_ROOM, &bytes, error, ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    for (unsigned int word = 0u; word < ENTRY_CHANGE_WORDS; word += 1u)
    {
        words[word] = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &part[8u * word], .width = MMGR_ENDIAN_64);
    }
    change->kind = words[0];
    change->member = words[1];
    change->at = words[2];
    change->count = words[3];
    // a file of the system ends below 2^63 bytes, and so does each write to one
    return ENGINE_CHECK((change->count == (bytes - ENTRY_CHANGE_ROOM)) && (change->at <= (~0ULL >> 1u)) &&
                            (change->count <= ((~0ULL >> 1u) - change->at)) &&
                            (((change->kind == ENTRY_CHANGE_WRITE) && (change->count != 0ULL)) ||
                             ((change->kind == ENTRY_CHANGE_RESIZE) && (change->count == 0ULL))),
                        change, error, ENGINE_ERROR_LOGIC);
}

int entry_changes_walked(const char *shard, const EntryParts *parts, EntryChangeHeard each, void *context,
                         EngineSignum *last, EngineError *error)
{
    unsigned char *const set = entry_part_taken(shard, &parts->parts[parts->set], error);
    // Explicit cast writes the signum as its bytes
    unsigned char *const before = (unsigned char *)last;
    int ok = (set != EMBED_NULL) && entry_change_hashed(set, parts->parts[parts->set].count, before, error);
    platform_cell_released(set, platform_place_g_program_owner);
    for (unsigned long long part = parts->set + 1ULL; ok && (part < parts->count); part += 1ULL)
    {
        // The signum before the change goes right before its words, and one hash then takes the whole run
        const unsigned long long bytes = parts->parts[part].count;
        unsigned char *const run = (unsigned char *)platform_cell_taken(
            (embed_word)(ENGINE_SIGNUM_BYTES + bytes) + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned char fresh[ENGINE_SIGNUM_BYTES];
        EntryChange change = {0ULL, 0ULL, 0ULL, 0ULL};
        ok = ENGINE_CHECK(run != EMBED_NULL, &run, error, ENGINE_ERROR_RESOURCE) &&
             (krep_shard_part_read(shard, &parts->parts[part], &run[ENGINE_SIGNUM_BYTES], error) != 0) &&
             entry_change_read(&run[ENGINE_SIGNUM_BYTES], bytes, &change, error);
        if (ok)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run, .src = before, .bytes = ENGINE_SIGNUM_BYTES);
        }
        // the run without the signum at its end has as many bytes as the part, whose own signum it leaves out
        ok = ok && entry_change_hashed(run, bytes, fresh, error) &&
             ENGINE_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = fresh, .other = &run[bytes],
                                     .bytes = ENGINE_SIGNUM_BYTES) == 0,
                          &parts->parts[part], error, ENGINE_ERROR_LOGIC) &&
             ((each == EMBED_NULL) ||
              (each(context, &change, &run[ENGINE_SIGNUM_BYTES + ENTRY_CHANGE_HEAD_BYTES]) != 0));
        if (ok)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = before, .src = fresh, .bytes = ENGINE_SIGNUM_BYTES);
        }
        platform_cell_released(run, platform_place_g_program_owner);
    }
    return ok;
}

int entry_change_pushed(const char *shard, const EntryChange *change, const unsigned char *bytes, EngineSignum *last,
                        EngineError *error)
{
    const unsigned long long part_bytes = ENTRY_CHANGE_ROOM + change->count;
    unsigned char *const run = (unsigned char *)platform_cell_taken(
        (embed_word)(ENGINE_SIGNUM_BYTES + part_bytes) + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!ENGINE_CHECK(run != EMBED_NULL, &run, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    unsigned char *const part = &run[ENGINE_SIGNUM_BYTES];
    const unsigned long long words[ENTRY_CHANGE_WORDS] = {change->kind, change->member, change->at, change->count};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = run, .src = last, .bytes = ENGINE_SIGNUM_BYTES);
    for (unsigned int word = 0u; word < ENTRY_CHANGE_WORDS; word += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &part[8u * word], .val = words[word],
                         .width = MMGR_ENDIAN_64);
    }
    if (change->count != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &part[ENTRY_CHANGE_HEAD_BYTES], .src = bytes,
                   .bytes = (embed_word)change->count);
    }
    unsigned char *const signum = &part[ENTRY_CHANGE_HEAD_BYTES + change->count];
    const KrepShardPart pushed = {KSH_PART_CHANGE, part, part_bytes, 0ULL};
    const int ok =
        entry_change_hashed(run, part_bytes, signum, error) && (krep_shard_appended(shard, &pushed, error) != 0);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = last, .src = signum, .bytes = ENGINE_SIGNUM_BYTES);
    }
    platform_cell_released(run, platform_place_g_program_owner);
    return ok;
}

int entry_change_placed(const char *path, const EntryChange *change, const unsigned char *bytes, EngineError *error)
{
    if (change->kind == ENTRY_CHANGE_WRITE)
    {
        return ENGINE_IO(platform_file_written_at(path, change->at, bytes, change->count) != 0, path, error);
    }
    static const unsigned char none[1] = {0u};
    unsigned long long size = 0ULL;
    // a file grows by a last byte of 0, and the system reads the gap before it as 0
    return ENGINE_IO(platform_file_size(path, &size) != 0, path, error) &&
           ENGINE_IO((change->at > size) ? (platform_file_written_at(path, change->at - 1ULL, none, 1ULL) != 0)
                                         : (platform_file_cut(path, change->at) != 0),
                     path, error);
}

// where entry_changes_filed puts each change
typedef struct
{
    const char *folder;
    const EngineSideBytes *side;
    unsigned long long members;
    EngineError *error;
} EntryChangeFolder;

static int entry_change_filed(void *context, const EntryChange *change, const unsigned char *bytes)
{
    const EntryChangeFolder *const filed = (const EntryChangeFolder *)context;
    if (!ENGINE_CHECK(change->member < filed->members, change, filed->error, ENGINE_ERROR_LOGIC))
    {
        return 0;
    }
    if (filed->folder == EMBED_NULL)
    {
        return 1;
    }
    char path[ENTRY_PATH_CAPACITY];
    const unsigned long long name = filed->side->name_start[change->member];
    return entry_member_path(filed->folder, filed->side->names + name,
                             filed->side->name_start[change->member + 1ULL] - name, path, EMBED_SIZEOF(path),
                             filed->error) &&
           entry_change_placed(path, change, bytes, filed->error);
}

int entry_changes_filed(const char *shard, const EntryParts *parts, const EngineSideBytes *side, const char *folder,
                        EngineError *error)
{
    EngineSignum last;
    // a store has a file for each leaf, and any other parent is one file (entry_parent_listed)
    const EntryChangeFolder filed = {folder, side, (parts->parent == KREP_PARENT_ZARR) ? side->leaves : 1ULL, error};
    // Explicit cast gives the walk the context, which entry_change_filed reads alone
    return entry_changes_walked(shard, parts, entry_change_filed, (void *)&filed, &last, error);
}

unsigned long long entry_changes_counted(const char *shard)
{
    EntryParts parts;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (!entry_parts_read(shard, &parts, &error))
    {
        return 0ULL;
    }
    entry_parts_given(&parts);
    return parts.count - parts.set - 1ULL;
}
