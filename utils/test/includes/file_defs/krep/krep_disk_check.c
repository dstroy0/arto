// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// krep_disk_check.c: the writes and the reads of arto's store of k-files (krep_disk.c), on a disk in memory. A write of
// a crystal or a shard goes beside its place and then to the device. It then goes into its place, and the names of its
// folder go to the device.
//
// A read of a crystal or of a part of a shard goes past the cache of the system. The walk of a shard's tags reads
// through the cache, after the shard went to the device. A stop of the process after any step of a write leaves one of
// three states at the place. These are no file, the file that was there, or the whole new file. The check takes
// krep_io.c, krep_sections.c, krep_disk.c and the writer of whole_file.c whole, with the calls of the disk through this
// file.
//
// The disk of the check stops where the process stops, and so the check models a stop of the process alone. A loss of
// power can lose what the device holds in its own cache. No check here models that.
//
//     utils/test/includes/file_defs/krep/krep_disk_check.sh
#include "platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_FILES 4u
#define CHECK_NAME_BYTES 64u
#define CHECK_FILE_BYTES (1u << 16u)
#define CHECK_EVENTS 64u
#define CHECK_HANDLE_BASE 3LL

// the calls of the disk that the log holds
#define CHECK_MADE 1u
#define CHECK_PUT 2u
#define CHECK_CLOSED 3u
#define CHECK_PLACED 4u
#define CHECK_FOLDER 5u
#define CHECK_REMOVED 6u
#define CHECK_WRITTEN 7u
#define CHECK_APPENDED 8u
#define CHECK_MAPPED 9u
#define CHECK_UNCACHED 10u
#define CHECK_READ_AT 11u
#define CHECK_OPENED 12u

// A file of the disk of the check: whether it is there, its name, its count of bytes and its bytes
typedef struct
{
    int used;
    char name[CHECK_NAME_BYTES];
    unsigned long long size;
    unsigned char bytes[CHECK_FILE_BYTES];
} CheckFile;

static unsigned int s_passed;
static unsigned int s_failed;
static CheckFile s_disk[CHECK_FILES];
static unsigned int s_log[CHECK_EVENTS];
static unsigned int s_logged;
// the folder that the last sync of a folder named
static char s_folder[CHECK_NAME_BYTES];
// the steps that change the disk, the step after which the process stops (0 for none), and 1 once it stopped
static unsigned int s_steps;
static unsigned int s_stop_after;
static int s_stopped;
// the call that fails, 0 for none
static unsigned int s_failing;
// the file whose remove fails where the call that fails is the remove
static const char *s_failing_name = "";

static void check_logged(unsigned int event)
{
    if (s_logged < CHECK_EVENTS)
    {
        s_log[s_logged] = event;
    }
    s_logged += 1u;
}

// 1 where the process runs a step that changes the disk, else 0. The step past `s_stop_after` stops the process, and
// it then changes nothing
static int check_step(unsigned int event)
{
    if (s_stopped != 0)
    {
        return 0;
    }
    s_steps += 1u;
    if ((s_stop_after != 0u) && (s_steps > s_stop_after))
    {
        s_stopped = 1;
        return 0;
    }
    check_logged(event);
    return 1;
}

static int check_named(const char *left, const char *right)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word other = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = right, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (length == other) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = length) == 0);
}

// the file of the disk at `path`, or EMBED_NULL
static CheckFile *check_found(const char *path)
{
    for (unsigned int at = 0u; at < CHECK_FILES; at += 1u)
    {
        if ((s_disk[at].used != 0) && check_named(s_disk[at].name, path))
        {
            return &s_disk[at];
        }
    }
    return EMBED_NULL;
}

// the file at `path` made anew, in place of any file there, or EMBED_NULL where the disk is full or the name too long
static CheckFile *check_fresh(const char *path)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    CheckFile *file = check_found(path);
    for (unsigned int at = 0u; (file == EMBED_NULL) && (at < CHECK_FILES); at += 1u)
    {
        file = (s_disk[at].used == 0) ? &s_disk[at] : EMBED_NULL;
    }
    if ((file == EMBED_NULL) || (length >= CHECK_NAME_BYTES))
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->name, .src = path, .bytes = length + 1u);
    file->used = 1;
    file->size = 0ULL;
    return file;
}

static int check_added(CheckFile *file, const void *data, unsigned long long count)
{
    if ((file == EMBED_NULL) || (count > (CHECK_FILE_BYTES - file->size)))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = file->bytes + file->size, .src = data, .bytes = (embed_word)count);
    file->size += count;
    return 1;
}

static long long check_file_made(const char *path)
{
    CheckFile *const file = check_step(CHECK_MADE) ? check_fresh(path) : EMBED_NULL;
    // the place of the file in the disk is below CHECK_FILES, and the handle is that place after the base
    return (file != EMBED_NULL) ? (CHECK_HANDLE_BASE + (long long)(file - s_disk)) : -1LL;
}

static int check_file_put(long long handle, const unsigned char *data, unsigned long long count)
{
    const long long place = handle - CHECK_HANDLE_BASE;
    return check_step(CHECK_PUT) && (place >= 0LL) && (place < (long long)CHECK_FILES) &&
           check_added(&s_disk[place], data, count);
}

static int check_file_closed(long long handle)
{
    (void)handle;
    return check_step(CHECK_CLOSED) && (s_failing != CHECK_CLOSED);
}

// the file at `beside` moved to `placed`, in place of any file there. A move that fails takes the file at `beside`
// away, as platform_file_placed does
static int check_file_placed(const char *beside, const char *placed)
{
    if (!check_step(CHECK_PLACED))
    {
        return 0;
    }
    CheckFile *const moved = check_found(beside);
    if (moved == EMBED_NULL)
    {
        return 0;
    }
    if (s_failing == CHECK_PLACED)
    {
        moved->used = 0;
        return 0;
    }
    CheckFile *const old = check_found(placed);
    if (old != EMBED_NULL)
    {
        old->used = 0;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = placed, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = moved->name, .src = placed, .bytes = length + 1u);
    return 1;
}

static int check_folder_synced(const char *path)
{
    if (!check_step(CHECK_FOLDER))
    {
        return 0;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length < CHECK_NAME_BYTES)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_folder, .src = path, .bytes = length + 1u);
    }
    return s_failing != CHECK_FOLDER;
}

// the file at `path` taken away. The remove of s_failing_name fails where the remove is the call that fails, and it
// then leaves the file
static int check_file_removed(const char *path)
{
    CheckFile *const file = check_step(CHECK_REMOVED) ? check_found(path) : EMBED_NULL;
    if ((s_failing == CHECK_REMOVED) && check_named(path, s_failing_name))
    {
        return 0;
    }
    if (file != EMBED_NULL)
    {
        file->used = 0;
    }
    return file != EMBED_NULL;
}

// The write in place, the append, the read through the cache and the map below stand in for calls that krep_disk.c
// must not make. A krep that makes one of them builds, and the check then fails it.
//
// A write of a whole file at its path, as the system makes it: the file made empty in its place, then its bytes
static __attribute__((unused)) int check_file_written(const char *path, const void *data, unsigned long long count)
{
    CheckFile *const file = check_step(CHECK_WRITTEN) ? check_fresh(path) : EMBED_NULL;
    return (file != EMBED_NULL) && check_step(CHECK_PUT) && check_added(file, data, count);
}

static __attribute__((unused)) int check_file_appended(const char *path, const void *data, unsigned long long count)
{
    return check_step(CHECK_APPENDED) && check_added(check_found(path), data, count);
}

static int check_file_size(const char *path, unsigned long long *bytes)
{
    const CheckFile *const file = check_found(path);
    *bytes = (file != EMBED_NULL) ? file->size : 0ULL;
    return file != EMBED_NULL;
}

static int check_read(const char *path, unsigned long long from, void *out, unsigned long long count,
                      unsigned long long *got)
{
    const CheckFile *const file = check_found(path);
    *got = 0ULL;
    if (file == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long left = (from < file->size) ? (file->size - from) : 0ULL;
    *got = (count < left) ? count : left;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = file->bytes + from, .bytes = (embed_word)*got);
    return 1;
}

static int check_file_read_uncached(const char *path, unsigned long long from, void *out, unsigned long long count,
                                    unsigned long long *got)
{
    check_logged(CHECK_UNCACHED);
    return check_read(path, from, out, count, got);
}

static __attribute__((unused)) int check_file_read_at(const char *path, unsigned long long from, void *out, unsigned long long count,
                              unsigned long long *got)
{
    check_logged(CHECK_READ_AT);
    return check_read(path, from, out, count, got);
}

static __attribute__((unused)) const unsigned char *check_file_mapped(const char *path, unsigned long long *size)
{
    check_logged(CHECK_MAPPED);
    const CheckFile *const file = check_found(path);
    *size = (file != EMBED_NULL) ? file->size : 0ULL;
    return (file != EMBED_NULL) ? file->bytes : EMBED_NULL;
}

static void check_file_unmapped(const unsigned char *bytes, unsigned long long size)
{
    (void)bytes;
    (void)size;
}

// The handle that the walk of a shard's tags keeps. The walk reads through the cache of the system. The handle holds
// the file and the place of its next read
static PlatformFile s_handle;
static const CheckFile *s_opened;
static unsigned long long s_opened_at;

static PlatformFile *check_file_open(const char *path, const char *mode)
{
    (void)mode;
    check_logged(CHECK_OPENED);
    s_opened = check_found(path);
    s_opened_at = 0ULL;
    return (s_opened != EMBED_NULL) ? &s_handle : EMBED_NULL;
}

static int check_file_seek(PlatformFile *file, long long offset, int whence)
{
    (void)file;
    (void)whence;
    // a place before the start of the file is a refusal
    s_opened_at = (offset >= 0LL) ? (unsigned long long)offset : s_opened_at;
    return (offset >= 0LL) ? 0 : -1;
}

static embed_word check_file_read_items(void *out, embed_word size, embed_word count, PlatformFile *file)
{
    (void)file;
    const unsigned long long left =
        ((s_opened != EMBED_NULL) && (s_opened_at < s_opened->size)) ? (s_opened->size - s_opened_at) : 0ULL;
    const unsigned long long whole = (size != 0u) ? (left / size) : 0ULL;
    // the whole items are at max `count`, an embed_word
    const embed_word items = (whole < count) ? (embed_word)whole : count;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = (items != 0u) ? (s_opened->bytes + s_opened_at) : s_disk[0].bytes,
               .bytes = items * size);
    s_opened_at += (unsigned long long)items * size;
    return items;
}

static int check_file_close(PlatformFile *file)
{
    (void)file;
    s_opened = EMBED_NULL;
    return 0;
}

#define platform_file_made check_file_made
#define platform_file_put check_file_put
#define platform_file_closed check_file_closed
#define platform_file_placed check_file_placed
#define platform_folder_synced check_folder_synced
#define platform_file_removed check_file_removed
#define platform_file_written check_file_written
#define platform_file_appended check_file_appended
#define platform_file_size check_file_size
#define platform_file_read_uncached check_file_read_uncached
#define platform_file_read_at check_file_read_at
#define platform_file_mapped check_file_mapped
#define platform_file_unmapped check_file_unmapped
#define platform_file_open check_file_open
#define platform_file_seek check_file_seek
#define platform_file_read_items check_file_read_items
#define platform_file_close check_file_close
#include "base/whole_file/whole_file.c"
#include "file_defs/krep/krep_io.c"
#include "file_defs/krep/krep_sections.c"
#include "file_defs/krep/disk/krep_disk.c"
#undef platform_file_made
#undef platform_file_put
#undef platform_file_closed
#undef platform_file_placed
#undef platform_folder_synced
#undef platform_file_removed
#undef platform_file_written
#undef platform_file_appended
#undef platform_file_size
#undef platform_file_read_uncached
#undef platform_file_read_at
#undef platform_file_mapped
#undef platform_file_unmapped
#undef platform_file_open
#undef platform_file_seek
#undef platform_file_read_items
#undef platform_file_close

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// the disk emptied, the log emptied, and the process set to stop after `stop_after` steps (0 for none) with the call
// `failing` refused (0 for none)
static void check_reset(unsigned int stop_after, unsigned int failing)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_disk, .bytes = EMBED_SIZEOF(s_disk), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_folder, .bytes = EMBED_SIZEOF(s_folder), .val = 0);
    s_logged = 0u;
    s_steps = 0u;
    s_stop_after = stop_after;
    s_stopped = 0;
    s_failing = failing;
}

// 1 where the log holds `events`, `count` of them, in that order and no other
static int check_events(const unsigned int *events, unsigned int count)
{
    return (s_logged == count) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_log, .other = events,
                       .bytes = (embed_word)count * EMBED_SIZEOF(unsigned int)) == 0);
}

// 1 where the log holds `event`
static int check_has(unsigned int event)
{
    int has = 0;
    for (unsigned int at = 0u; (at < s_logged) && (at < CHECK_EVENTS); at += 1u)
    {
        has = has || (s_log[at] == event);
    }
    return has;
}

// 1 where the file at `path` holds `count` bytes of `bytes`
static int check_holds(const char *path, const unsigned char *bytes, unsigned long long count)
{
    const CheckFile *const file = check_found(path);
    return (file != EMBED_NULL) && (file->size == count) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = file->bytes, .other = bytes, .bytes = (embed_word)count) == 0);
}

// the count of files on the disk
static unsigned int check_files(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < CHECK_FILES; at += 1u)
    {
        count += (s_disk[at].used != 0) ? 1u : 0u;
    }
    return count;
}

static unsigned char s_new[4096];
static unsigned char s_old[3000];
static unsigned char s_back[4096];

// the bytes of a crystal and of the crystal it replaces, from a fixed walk
static void check_filled(void)
{
    unsigned long long walk = 0xD1B54A32D192ED03ULL;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_new); at += 1u)
    {
        walk ^= walk << 13u;
        walk ^= walk >> 7u;
        walk ^= walk << 17u;
        // Explicit cast keeps the low byte of the walk
        s_new[at] = (unsigned char)walk;
        s_old[at % EMBED_SIZEOF(s_old)] = (unsigned char)(walk >> 8u);
    }
}

// the old crystal put at the place before the run, with no step of the run
static void check_old_placed(void)
{
    CheckFile *const file = check_fresh("out/x.kcr");
    (void)check_added(file, s_old, EMBED_SIZEOF(s_old));
}

// A write of the crystal that stops after each of its steps in turn, with an old crystal at the place where `old` is 1.
// Each stop must leave at the place no file, the old crystal or the whole new one. Any other file at the place fails
static int check_stops(int old, unsigned int *stops)
{
    int holds = 1;
    *stops = 0u;
    for (unsigned int after = 1u; after < 16u; after += 1u)
    {
        check_reset(0u, 0u);
        if (old != 0)
        {
            check_old_placed();
        }
        s_stop_after = after;
        (void)krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
        const int none = (check_found("out/x.kcr") == EMBED_NULL) && (old == 0);
        const int was = (old != 0) && check_holds("out/x.kcr", s_old, EMBED_SIZEOF(s_old));
        const int whole = check_holds("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
        holds = holds && (none || was || whole);
        *stops += (s_stopped != 0) ? 1u : 0u;
    }
    return holds;
}

// The most steps of a write over a sealed crystal. A seal puts each of its leaves as a step of its own
#define CHECK_SEAL_STEPS 4096u

// the seals of the old crystal and of the new one
static CheckFile s_seal_old;
static CheckFile s_seal_new;

// A whole write with a seal of `count` bytes of `bytes` puts a seal beside them. That seal goes into `seal`. The result
// is 1, or 0 where the write fails
static int check_seal_made(const unsigned char *bytes, unsigned long long count, CheckFile *seal)
{
    check_reset(0u, 0u);
    krep_disk_sealing(1);
    const int wrote = krep_store_written("out/x.kcr", bytes, count);
    krep_disk_sealing(0);
    const CheckFile *const file = check_found("out/x.kcr.ksg");
    if ((wrote == 0) || (file == EMBED_NULL))
    {
        return 0;
    }
    *seal = *file;
    return 1;
}

// the old crystal and its seal put at the place before the run, with no step of the run
static void check_old_sealed_placed(void)
{
    check_old_placed();
    CheckFile *const seal = check_fresh("out/x.kcr.ksg");
    (void)check_added(seal, s_seal_old.bytes, s_seal_old.size);
}

// A write goes over the old crystal and its seal, with a seal where `sealed` is 1. It stops after each step in turn. With
// no seal, a stop leaves the old crystal with its seal or none, or the new one with none. With a seal, a stop leaves the
// old crystal with its seal, or the new one beside the old seal or its own. The count in `between` is of the stops
// between the two steps. These leave a crystal beside no seal or the old seal
static int check_seal_stops(int sealed, unsigned int *stops, unsigned int *between)
{
    int holds = 1;
    *stops = 0u;
    *between = 0u;
    int stopped = 1;
    for (unsigned int after = 1u; stopped && (after < CHECK_SEAL_STEPS); after += 1u)
    {
        check_reset(0u, 0u);
        check_old_sealed_placed();
        s_stop_after = after;
        krep_disk_sealing(sealed);
        (void)krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
        krep_disk_sealing(0);
        const int old_file = check_holds("out/x.kcr", s_old, EMBED_SIZEOF(s_old));
        const int new_file = check_holds("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
        const int old_seal = check_holds("out/x.kcr.ksg", s_seal_old.bytes, s_seal_old.size);
        const int new_seal = check_holds("out/x.kcr.ksg", s_seal_new.bytes, s_seal_new.size);
        const int no_seal = check_found("out/x.kcr.ksg") == EMBED_NULL;
        const int left = (sealed != 0) ? ((old_file && old_seal) || (new_file && (old_seal || new_seal)))
                                       : ((old_file && (old_seal || no_seal)) || (new_file && no_seal));
        holds = holds && left;
        *stops += (s_stopped != 0) ? 1u : 0u;
        *between += ((sealed != 0) ? (new_file && old_seal) : (old_file && no_seal)) ? 1u : 0u;
        stopped = s_stopped;
    }
    // the last write ran whole: it leaves the new crystal with its own seal, or with none
    return holds && !stopped;
}

// A shard of one part written, and its write stopped after each of its steps in turn. Each stop must leave no shard at
// the place or the whole shard
static int check_shard_stops(unsigned int *stops, unsigned long long *whole_bytes)
{
    EngineError error;
    KrepShardPart part = {KSH_PART_CRYSTAL, s_new, EMBED_SIZEOF(s_new), 0ULL};
    check_reset(0u, 0u);
    int holds = krep_shard_begun("out/x.ksh", 1u, &error) && krep_shard_appended("out/x.ksh", &part, &error) &&
                krep_shard_ended("out/x.ksh", 1, &error);
    const CheckFile *const shard = check_found("out/x.ksh");
    holds = holds && (shard != EMBED_NULL);
    static unsigned char s_whole[CHECK_FILE_BYTES];
    *whole_bytes = (shard != EMBED_NULL) ? shard->size : 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_whole, .src = (shard != EMBED_NULL) ? shard->bytes : s_whole,
               .bytes = (embed_word)*whole_bytes);
    *stops = 0u;
    for (unsigned int after = 1u; holds && (after < 16u); after += 1u)
    {
        check_reset(after, 0u);
        (void)krep_shard_begun("out/x.ksh", 1u, &error);
        (void)krep_shard_appended("out/x.ksh", &part, &error);
        (void)krep_shard_ended("out/x.ksh", 1, &error);
        holds = (check_found("out/x.ksh") == EMBED_NULL) || check_holds("out/x.ksh", s_whole, *whole_bytes);
        *stops += (s_stopped != 0) ? 1u : 0u;
        // a stopped shard leaves its writer open. The process runs again, and the end of no whole shard closes it
        s_stopped = 0;
        s_stop_after = 0u;
        (void)krep_shard_ended("out/x.ksh", 0, &error);
    }
    return holds;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_filled();

    // a write with no seal takes away the old seal before the crystal goes into its place, and it finds none here
    static const unsigned int written[6] = {CHECK_MADE,   CHECK_PUT,   CHECK_CLOSED,
                                            CHECK_REMOVED, CHECK_PLACED, CHECK_FOLDER};
    check_reset(0u, 0u);
    const int wrote = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("write",
               "a crystal goes beside its place and to the device, the old seal goes, then the crystal goes into its "
               "place, then its folder's names",
               wrote && check_events(written, 6u));
    check_line("write", "the place holds the crystal, the folder synced is its folder, and no other file stays",
               check_holds("out/x.kcr", s_new, EMBED_SIZEOF(s_new)) && check_named(s_folder, "out") &&
                   (check_files() == 1u));

    s_logged = 0u;
    KrepFileRead read;
    const int taken = krep_file_taken(&read, "out/x.kcr");
    const int same = taken && (read.size == EMBED_SIZEOF(s_new)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = read.bytes, .other = s_new,
                                 .bytes = EMBED_SIZEOF(s_new)) == 0);
    krep_file_given(&read);
    check_line("read", "a read of the crystal goes past the cache of the system and maps no file",
               same && check_has(CHECK_UNCACHED) && !check_has(CHECK_MAPPED) && !check_has(CHECK_READ_AT));

    unsigned int stops = 0u;
    check_line("stop", "a stop after each step of a new crystal leaves no crystal or the whole one",
               check_stops(0, &stops) && (stops != 0u));
    check_line("stop", "a stop after each step over an old crystal leaves the old one or the whole new one",
               check_stops(1, &stops) && (stops != 0u));

    check_reset(0u, CHECK_CLOSED);
    check_old_placed();
    const int unclosed = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("refuse", "a close that fails gives 0, leaves the old crystal and no file beside it",
               (unclosed == 0) && check_holds("out/x.kcr", s_old, EMBED_SIZEOF(s_old)) && (check_files() == 1u));
    check_reset(0u, CHECK_PLACED);
    const int unplaced = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("refuse", "a move that fails gives 0 and leaves no file", (unplaced == 0) && (check_files() == 0u));
    check_reset(0u, CHECK_FOLDER);
    const int unsynced = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("refuse", "a sync of the folder that fails gives 0", unsynced == 0);

    const int seals = check_seal_made(s_old, EMBED_SIZEOF(s_old), &s_seal_old) &&
                      check_seal_made(s_new, EMBED_SIZEOF(s_new), &s_seal_new) &&
                      ((s_seal_old.size != s_seal_new.size) ||
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_seal_old.bytes, .other = s_seal_new.bytes,
                                   .bytes = (embed_word)s_seal_old.size) != 0));
    check_reset(0u, 0u);
    check_old_sealed_placed();
    const int unsealed = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("seal", "a write with no seal over a sealed crystal leaves the new crystal and no seal",
               seals && unsealed && check_holds("out/x.kcr", s_new, EMBED_SIZEOF(s_new)) &&
                   (check_found("out/x.kcr.ksg") == EMBED_NULL) && (check_files() == 1u));
    unsigned int between = 0u;
    check_line("seal",
               "a stop after each step of a write with no seal leaves the old crystal with its seal or none, or the new "
               "one with none",
               seals && check_seal_stops(0, &stops, &between) && (stops != 0u) && (between != 0u));
    check_line("seal",
               "a stop after each step of a write with a seal leaves the old crystal with its seal, or the new one beside "
               "the old seal or its own",
               seals && check_seal_stops(1, &stops, &between) && (stops != 0u) && (between != 0u));
    check_reset(0u, CHECK_REMOVED);
    s_failing_name = "out/x.kcr.ksg";
    check_old_sealed_placed();
    const int unremoved = krep_store_written("out/x.kcr", s_new, EMBED_SIZEOF(s_new));
    check_line("refuse", "a seal that does not go gives 0 and leaves the old crystal, its seal and no file beside them",
               seals && (unremoved == 0) && check_holds("out/x.kcr", s_old, EMBED_SIZEOF(s_old)) &&
                   check_holds("out/x.kcr.ksg", s_seal_old.bytes, s_seal_old.size) && (check_files() == 2u));

    unsigned long long shard_bytes = 0ULL;
    check_line("shard", "a stop after each step of a shard leaves no shard or the whole one",
               check_shard_stops(&stops, &shard_bytes) && (stops != 0u) && (shard_bytes > EMBED_SIZEOF(s_new)));
    check_reset(0u, 0u);
    EngineError error;
    KrepShardPart part = {KSH_PART_CRYSTAL, s_new, EMBED_SIZEOF(s_new), 0ULL};
    const int shard = krep_shard_begun("out/x.ksh", 1u, &error) && krep_shard_appended("out/x.ksh", &part, &error) &&
                      krep_shard_ended("out/x.ksh", 1, &error);
    check_line("shard", "a shard is in its place with its folder's names only after its last step",
               shard && (s_logged >= 3u) && (s_log[s_logged - 2u] == CHECK_PLACED) &&
                   (s_log[s_logged - 1u] == CHECK_FOLDER) && check_named(s_folder, "out"));
    // the walk of the tags reads through one handle and the cache. The tags went to the device before the walk, and a
    // flip in a clean page of the cache never reaches the device
    KrepShardPart parts[2];
    unsigned long long count = 0ULL;
    unsigned int parent = 0u;
    const int indexed = krep_shard_indexed("out/x.ksh", &parent, parts, 2ULL, &count, &error) && (count == 1ULL) &&
                        (parts[0].count == EMBED_SIZEOF(s_back));
    s_logged = 0u;
    const int part_read = indexed && krep_shard_part_read("out/x.ksh", &parts[0], s_back, &error) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_back, .other = s_new,
                                      .bytes = EMBED_SIZEOF(s_new)) == 0);
    check_line("shard", "the part of a shard reads past the cache of the system",
               part_read && check_has(CHECK_UNCACHED) && !check_has(CHECK_READ_AT) && !check_has(CHECK_MAPPED) &&
                   !check_has(CHECK_OPENED));

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  krep_disk_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
