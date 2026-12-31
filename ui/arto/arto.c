// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// arto.c: the compressor of a source into its crystal, on the host. It links the crystal's bridges of C in
// includes/compute/entry. It runs the bodies that the engine runs: the same read, code, seal, read back and bridge. It
// links no C library.
//
// `arto [-f] [-k] [-r] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal,form,...>]
// <source>...` compresses each source. A source is a file, or a folder that is one store, such as a zarr. The flag -P
// names what the coder favors among the forms of a crystal's stream (entry_crystal.h).
// `arto -d [-o <folder>] <in.kcr>...` writes each parent again. `arto -t <in.kcr>...` checks each crystal, and
// `arto -l <in.kcr>...` reads each crystal's head. The flag -p with any run gives the time of each phase after it.
//
// A crystal takes the modify time of its source, and the mode of a file. A source goes once its crystal checks and the
// bridge writes the whole source again byte for byte. The flag -k keeps it. The flag -r walks a folder for its
// sources, or for its crystals under -d, -t and -l. The flags -q, -v, --tsv, -T, -h and -V are as arto_usage gives
// them. The run ends with 0 where each path passes, 1 where one fails, and 2 where arto cannot read the words.
//
// `arto -F <folder> [-W] [-o <cache>] <in.kcr>...` mounts the crystals' parents at the folder, read only, until
// `fusermount3 -u <folder>`. A parent's files show at once. The bridge writes a parent into the cache only as a reader
// opens one of its files. With -W the folder takes writes, and each goes into the shard on top of its parts. A read
// waits for its own bytes alone. On Linux alone, through FUSE (platform_mount.h).
//
// `arto --pack <in.ksh>...` compresses the files of a shard again, with the writes on top of it in them. The new
// shard takes the place of the old one once it gives those files back.
//
// `arto -N [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal>] <source>` runs the sieve of the set N*
// over the source. It reports each term's bytes against kcr's crystal. It writes no file (arto_sieve.c). -P's goal
// picks the readers that the sieve offers. An image that -M tiles goes through the sieve one tile at a time.
//
// A FITS source of two or more images goes into a shard, <out.ksh>, a crystal for each image and the construction set
// they share.
//
// The flag -M is the memory arto works in. The platform places a pool of that many bytes, and the pool refuses a take
// past it. A FITS or TIFF image whose crystal does not fit it goes into a shard as a grid of square tiles. A tile that
// is not one value throughout has a crystal. With no -M the host's pool is the budget.
//
// A build that links the device (build_arto_device.sh) keeps the device's staging region in the host pool. Its tiles
// thus fit -M less that region, and the pool of the device takes the same bytes. Where -M names none, the default
// pool of the device is the budget, and a large image there goes into tiles too. A decode or a check on the device
// takes the -M of the compress. The lower of a crystal takes its lanes on the device.
// Each call above takes a .ksh where it takes a .kcr
#include "../../includes/compute/entry/entry_crystal.h"
#include "arto_sieve.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/entry/entry_change.h"
#include "embed_atomic.h"
#include "file_defs/krep/disk/krep_disk.h"
#include "file_defs/ksg/ksg.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "platform/platform_mount.h"

// The pool where no -M names one. A crystal holds a whole sample in memory while it codes, and the pool takes its
// pages only as the program touches them
static const unsigned long long s_pool_bytes = 1ULL << 33;

#define ARTO_LINE_BYTES 4096u

#define ARTO_COMPRESS 0u
#define ARTO_DECOMPRESS 1u
#define ARTO_TEST 2u
#define ARTO_LIST 3u
#define ARTO_MOUNT 4u
#define ARTO_SIEVE 5u
#define ARTO_HELP 6u
#define ARTO_VERSION 7u
#define ARTO_PACK 8u

// the revision of the tree that the build compiled, which build_arto.sh names
#ifndef ARTO_REVISION
#define ARTO_REVISION "unknown"
#endif

typedef struct
{
    unsigned int mode;
    int force;
    // 1 where -k keeps each source after its crystal checks
    int keep;
    // 1 where -r walks each folder that is no store for its sources
    int recursive;
    // 1 where -q writes no line of a source that passes, and 1 where -v adds the time of each and the summary
    int quiet;
    int verbose;
    // 1 where --tsv writes the lines of -t and -l as a table of tabs
    int tsv;
    // the threads that -T names at most, 0 where it names none
    unsigned int threads;
    // 1 where -n names a channel
    int channeled;
    // 1 where -p asks for the time of each phase after the run
    int phases;
    // 1 where -s asks for a seal (.ksg) beside each file of the crystal
    int sealed;
    const char *out;
    // 1 where -W lets the mount take writes
    int writes;
    // the folder that -F mounts
    const char *folder;
    const char *member;
    // The letters of -a in lower case, as the engine names its axes, or EMBED_NULL where -a names none. A writer of
    // TIFF or OME names them in upper case, and -a takes either
    const char *axes;
    char axes_folded[ENGINE_ARRAY_RANK + 1u];
    unsigned int channel;
    unsigned long long memory;
    // what -P asks the coder to favor among the forms (entry_crystal.h)
    EntryPrefer prefer;
    int first_path;
    int argc;
    char **argv;
} ArtoArgs;

// The words of the run that each line reads, -q and --tsv. The process sets them once, before its first path, and
// keeps them to its end
static int s_arto_quiet = 0;
static int s_arto_tsv = 0;

static unsigned long long arto_length(const char *text)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
}

static int arto_same(const char *left, const char *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = left, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = right,
                      .ci = EMBED_FALSE) != 0;
}

// 1 where the `length` bytes at `word` are the text `name`
static int arto_word_is(const char *word, unsigned long long length, const char *name)
{
    return (arto_length(name) == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = word, .other = name, .bytes = (embed_word)length) == 0);
}

// The preference that -P names: goals and forms, split by commas. One goal at most, and the size where -P names none.
// The forms that -P names make the set, and every form is in it where -P names none. 0 where a word names neither
static int arto_preferred(const char *text, EntryPrefer *prefer)
{
    static const char *const goal_names[3] = {"size", "encode", "decode"};
    static const unsigned int goal_values[3] = {ENTRY_GOAL_SIZE, ENTRY_GOAL_ENCODE, ENTRY_GOAL_DECODE};
    static const char *const form_names[5] = {"words", "ranks", "flat", "bytes", "raw"};
    static const unsigned int form_values[5] = {ENTRY_FORM_WORDS, ENTRY_FORM_RANKS, ENTRY_FORM_FLAT, ENTRY_FORM_BYTES,
                                                ENTRY_FORM_RAW};
    prefer->goal = ENTRY_GOAL_SIZE;
    prefer->forms = 0u;
    unsigned int goals = 0u;
    const char *word = text;
    for (;;)
    {
        const unsigned long long length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ",");
        int known = 0;
        for (unsigned int at = 0u; at < 3u; at += 1u)
        {
            const int named = arto_word_is(word, length, goal_names[at]);
            prefer->goal = named ? goal_values[at] : prefer->goal;
            goals += named ? 1u : 0u;
            known |= named;
        }
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            const int named = arto_word_is(word, length, form_names[at]);
            prefer->forms |= named ? form_values[at] : 0u;
            known |= named;
        }
        if ((known == 0) || (goals > 1u))
        {
            return 0;
        }
        if (word[length] == '\0')
        {
            return 1;
        }
        word = &word[length + 1ULL];
    }
}

// The line on the error stream where `errors` is 1, else on the output. Under -q a line of the output goes nowhere
static void arto_say(int errors, VerbaLinea *line)
{
    if (mmgr_line_ok(line) && ((errors != 0) || (s_arto_quiet == 0)))
    {
        const embed_word length = mmgr_line_finish(line);
        platform_terminal_write(errors, line->out, length);
    }
}

static void arto_text(int errors, const char *text)
{
    platform_terminal_write(errors, text, arto_length(text));
}

// the use of arto, on the error stream where `errors` is 1
static void arto_usage(int errors)
{
    arto_text(
        errors,
        "use: arto [-f] [-k] [-r] [-s] [-o <out.kcr>] [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>]\n"
        "     [-P <goal,form,...>] <source>...\n"
        "     a source is a file, or a folder that is one store, such as a zarr\n"
        "     arto -d [-r] [-o <folder>] <in.kcr>...\n"
        "     arto -t [-r] [--tsv] <in.kcr>...\n"
        "     arto -l [-r] [--tsv] <in.kcr>...\n"
        "     arto -h | --help, and arto -V | --version\n"
        "     the crystal of a source takes its modify time and its mode, and -d gives them to each file\n"
        "     it writes. A source goes once its crystal checks and the bridge writes it again byte for byte.\n"
        "     A format with no bridge keeps its source, and -k keeps each source. -m and -n keep it too\n"
        "     -f writes over a crystal at the path. Its construction set goes to the path first, then the\n"
        "     crystal. A stop between the two leaves the old crystal with the new set, and the source stays\n"
        "     -r walks each folder that is no store for the sources that arto reads, or for the crystals\n"
        "     (.kcr) and the shards (.ksh) under -d, -t and -l. -o takes one path and no -r\n"
        "     -q writes no line of a path that passes, and -v adds the time of each path. A run of many\n"
        "     paths ends with a line of its counts on the error stream. A run ends with 0 where each path\n"
        "     passes, 1 where one fails, and 2 where arto cannot read the words\n"
        "     --tsv writes -t and -l as a table: a line of names, then a line of fields for each path\n"
        "     -T <threads> runs the work on that many threads at most\n"
        "     arto -F <folder> [-W] [-o <cache>] <in.kcr>...\n"
        "     arto -N [-m <member>] [-a <axes>] [-n <channel>] [-M <bytes>] [-P <goal>] <source>\n"
        "     -N runs the sieve of the noise catalog over the source and writes no file. Under the size\n"
        "     it offers each reader with a term, and under the encode or the decode only those that pay alone.\n"
        "     An image that -M tiles runs the sieve over each tile, one tile in memory at a time\n"
        "     -F mounts each parent at <folder>/<in.kcr>.parent, read only, and writes a parent into the\n"
        "     cache (<folder>.cache where -o names none) as a reader opens one of its files; Linux alone\n"
        "     arto --pack [-M <bytes>] [-a <axes>] [-P <goal>] <in.ksh>...\n"
        "     --pack compresses the files of a shard with its writes in them, checks the result against them, and\n"
        "     then puts it in the place of the shard. The -M and -a of the first compress give the same tiles. A\n"
        "     shard whose files give no shard again stays as it is\n"
        "     -W lets the mount of one shard take writes: each goes into the shard as a part of its own, after\n"
        "     the crystals, and -d, -t, -l and a later -F read the files with every write in them\n"
        "     a FITS source of many images gives <source>.ksh, a shard, and -d, -t and -l take it\n"
        "     a zarr store whose chunks are raw, zstd, zlib, gzip, or blosc of lz4 gives a shard too, and so\n"
        "     does an N5 store whose blocks are raw, zlib or gzip. -d writes each file back\n"
        "     -M is the bytes of arto's memory, the pool where none is named; a FITS or TIFF image whose\n"
        "     crystal passes it goes into a shard as tiles, and -a names the axes of a TIFF's tiles\n"
        "     -s writes a seal (.ksg) beside each file of the crystal; arto writes none without it\n"
        "     -p with any run gives the milliseconds of each phase of the work after it\n"
        "     -P names what the coder favors: one goal of size (the default), encode or decode, and the\n"
        "     forms it may take, words, ranks, flat, bytes and raw (all where none is named). The size codes\n"
        "     each form and keeps the least. The encode and the decode code the one form whose coder runs\n"
        "     over the fewest lanes, and the words keep the tower's code. The flat, bytes and raw forms of\n"
        "     the words code there only where the set names no words. The words stay where no form named\n"
        "     holds\n");
}

// The failure of one path: the path, what failed, and the engine's error, its type, its part, its site and the status
// the system gave
static void arto_failed(const char *path, const char *what, const EngineError *error)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "arto: ");
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": ");
    mmgr_line_put(&line, what);
    // a refusal of arto's own, before any engine call, latched no error and has none to give
    if (error->type == ENGINE_ERROR_NONE)
    {
        mmgr_line_ch(&line, '\n');
        arto_say(1, &line);
        return;
    }
    // A fault of the form of a k-file names the file from its head (krep_head.h). The name gives its type, and the
    // number of its layout against the numbers of this reader. The checks of krep and of the seal of entry find such
    // a fault. A fault of the disk, of memory or of a format inside the file has no such name
    if ((error->type == ENGINE_ERROR_LOGIC) &&
        ((error->module == ENGINE_MODULE_KREP) || (error->module == ENGINE_MODULE_ENGINE)))
    {
        char named[ARTO_LINE_BYTES];
        VerbaLinea name = mmgr_line_over(named, EMBED_SIZEOF(named));
        if (krep_layout_said(path, &name) && mmgr_line_ok(&name))
        {
            mmgr_line_put(&line, ": ");
            mmgr_line_put(&line, named);
        }
    }
    mmgr_line_put(&line, " (error type ");
    mmgr_line_decimal(&line, (unsigned long long)error->type, 1u);
    mmgr_line_put(&line, ", part ");
    mmgr_line_decimal(&line, (unsigned long long)error->module, 1u);
    mmgr_line_put(&line, ", site ");
    mmgr_line_decimal(&line, (unsigned long long)error->site, 1u);
    mmgr_line_put(&line, ", status ");
    mmgr_line_decimal_signed(&line, (long long)error->status);
    mmgr_line_put(&line, ")\n");
    arto_say(1, &line);
}

// the words parsed. 0 where they name no run arto has
static int arto_parsed(int argc, char **argv, ArtoArgs *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args, .bytes = EMBED_SIZEOF(*args), .val = 0);
    args->argc = argc;
    args->argv = argv;
    int at = 1;
    while ((at < argc) && (argv[at][0] == '-') && (argv[at][1] != '\0'))
    {
        const char *const word = argv[at];
        const int valued = arto_same(word, "-o") || arto_same(word, "-m") || arto_same(word, "-a") ||
                           arto_same(word, "-n") || arto_same(word, "-M") || arto_same(word, "-F") ||
                           arto_same(word, "-P") || arto_same(word, "-T");
        if (valued && ((at + 1) >= argc))
        {
            return 0;
        }
        if (arto_same(word, "-h") || arto_same(word, "--help"))
        {
            args->mode = ARTO_HELP;
        }
        else if (arto_same(word, "-V") || arto_same(word, "--version"))
        {
            args->mode = ARTO_VERSION;
        }
        else if (arto_same(word, "-k"))
        {
            args->keep = 1;
        }
        else if (arto_same(word, "-r"))
        {
            args->recursive = 1;
        }
        else if (arto_same(word, "-W"))
        {
            args->writes = 1;
        }
        else if (arto_same(word, "-q"))
        {
            args->quiet = 1;
        }
        else if (arto_same(word, "-v"))
        {
            args->verbose = 1;
        }
        else if (arto_same(word, "--tsv"))
        {
            args->tsv = 1;
        }
        else if (arto_same(word, "-T"))
        {
            const char *end = EMBED_NULL;
            const unsigned long long threads =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            if ((end == EMBED_NULL) || (*end != '\0') || (end == argv[at + 1]) || (threads == 0ULL) ||
                (threads > PLATFORM_EACH_WORKERS))
            {
                return 0;
            }
            // the count is at most PLATFORM_EACH_WORKERS, and it fits an unsigned int
            args->threads = (unsigned int)threads;
        }
        else if (arto_same(word, "-F"))
        {
            args->mode = ARTO_MOUNT;
            args->folder = argv[at + 1];
        }
        else if (arto_same(word, "-d"))
        {
            args->mode = ARTO_DECOMPRESS;
        }
        else if (arto_same(word, "-t"))
        {
            args->mode = ARTO_TEST;
        }
        else if (arto_same(word, "-N"))
        {
            args->mode = ARTO_SIEVE;
        }
        else if (arto_same(word, "-l"))
        {
            args->mode = ARTO_LIST;
        }
        else if (arto_same(word, "--pack"))
        {
            args->mode = ARTO_PACK;
        }
        else if (arto_same(word, "-f"))
        {
            args->force = 1;
        }
        else if (arto_same(word, "-p"))
        {
            args->phases = 1;
        }
        else if (arto_same(word, "-s"))
        {
            args->sealed = 1;
        }
        else if (arto_same(word, "-o"))
        {
            args->out = argv[at + 1];
        }
        else if (arto_same(word, "-P"))
        {
            if (arto_preferred(argv[at + 1], &args->prefer) == 0)
            {
                return 0;
            }
        }
        else if (arto_same(word, "-m"))
        {
            args->member = argv[at + 1];
        }
        else if (arto_same(word, "-a"))
        {
            const char *const letters = argv[at + 1];
            const unsigned long long count = arto_length(letters);
            // an array has ENGINE_ARRAY_RANK axes at max, and -a names each of them once
            if ((count == 0ULL) || (count > ENGINE_ARRAY_RANK))
            {
                return 0;
            }
            for (unsigned long long letter = 0ULL; letter < count; letter += 1ULL)
            {
                // Explicit casts read the byte as its code point, and take the folded letter back as a char
                args->axes_folded[letter] = (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (embed_u8)letters[letter]);
            }
            args->axes_folded[count] = '\0';
            args->axes = args->axes_folded;
        }
        else if (arto_same(word, "-n"))
        {
            const char *end = EMBED_NULL;
            const unsigned long long channel =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            if ((end == EMBED_NULL) || (*end != '\0') || (end == argv[at + 1]) || (channel > 0xFFFFFFFFULL))
            {
                return 0;
            }
            args->channel = (unsigned int)channel;
            args->channeled = 1;
        }
        else if (arto_same(word, "-M"))
        {
            const char *end = EMBED_NULL;
            const unsigned long long memory =
                EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[at + 1], .end = &end, .base = 10);
            // a budget under one lane's working bytes holds no crystal at all
            if ((end == EMBED_NULL) || (*end != '\0') || (end == argv[at + 1]) || (memory < ENTRY_TILE_LANE_BYTES))
            {
                return 0;
            }
            args->memory = memory;
        }
        else
        {
            return 0;
        }
        at += valued ? 2 : 1;
    }
    args->first_path = at;
    const int paths = argc - at;
    if ((args->mode == ARTO_HELP) || (args->mode == ARTO_VERSION))
    {
        return 1;
    }
    // The flag -o names one output. A run with -o thus takes one path and walks no folder. A mount takes many, its parents
    // side by side, and the sieve takes one. The sieve prices every form, and a form that -P names there changes
    // nothing. Only -t and -l write a table
    const int walked = (args->mode == ARTO_COMPRESS) || (args->mode == ARTO_DECOMPRESS) || (args->mode == ARTO_TEST) ||
                       (args->mode == ARTO_LIST) || (args->mode == ARTO_PACK);
    const int formless = (args->mode != ARTO_SIEVE) || (args->prefer.forms == 0u);
    const int one = (args->mode == ARTO_SIEVE) || ((args->out != EMBED_NULL) && (args->mode != ARTO_MOUNT));
    const int tabled = (args->tsv == 0) || (args->mode == ARTO_TEST) || (args->mode == ARTO_LIST);
    return (paths >= 1) && formless && tabled && ((args->recursive == 0) || (walked && (args->out == EMBED_NULL))) &&
           ((one == 0) || (paths == 1));
}

// The pool of the run: the bytes that -M names, as the window's pool is the budget its setting names. The words
// parse before the pool is there, and the parse takes no cell. Words that do not parse leave the default, and
// program_main then refuses them
unsigned long long program_pool_bytes(int count, char **words)
{
    ArtoArgs args;
    return (arto_parsed(count, words, &args) && (args.memory != 0ULL)) ? args.memory : s_pool_bytes;
}

// `path` with `suffix` after it, into `out`. 0 where it does not fit
static int arto_suffixed(char *out, embed_word capacity, const char *path, const char *suffix)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, suffix);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

// the name of a path after its last folder
static const char *arto_base(const char *path)
{
    // a path takes the slash on every system, and the separator of its own system too
    const char separators[3] = {'/', platform_separator()[0], '\0'};
    const embed_word length = arto_length(path);
    return &path[length -
                 EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = separators)];
}

// 1 where `path` ends in `suffix`
static int arto_ends(const char *path, const char *suffix)
{
    const embed_word length = arto_length(path);
    const embed_word suffix_length = arto_length(suffix);
    return (length >= suffix_length) && arto_same(&path[length - suffix_length], suffix);
}

// 1 where `path` names a file of a crystal or a shard: the crystal, its construction set, a seal, or the shard
static int arto_crystal_file(const char *path)
{
    return arto_ends(path, ENTRY_CRYSTAL_SUFFIX) || arto_ends(path, KREP_CONSTRUCTION_SUFFIX) ||
           arto_ends(path, KSG_SUFFIX) || arto_ends(path, ENTRY_SHARD_SUFFIX);
}

// The modify time of `from` given to `to`, and its mode too where `moded` is 1. Where the system refuses one of them,
// `to` keeps its own
static void arto_stamped(const char *from, const char *to, int moded)
{
    unsigned long long modified = 0ULL;
    unsigned int mode = 0u;
    if (platform_file_modified(from, &modified))
    {
        (void)platform_file_modified_set(to, modified);
    }
    if ((moded != 0) && platform_file_mode(from, &mode))
    {
        (void)platform_file_mode_set(to, mode);
    }
}

// The file at `path` removed. A remove on POSIX does not read the file's mode. Windows refuses a file with no bit of a
// write. The file thus takes the bit of a write before the remove, and it takes its mode back where the remove fails.
// 1 where the file went
static int arto_file_gone(const char *path)
{
    unsigned int mode = 0u;
    const int read_only = platform_file_mode(path, &mode) && ((mode & 0200u) == 0u);
    if (read_only)
    {
        (void)platform_file_mode_set(path, mode | 0200u);
    }
    const int gone = platform_file_removed(path);
    if (read_only && (gone == 0))
    {
        (void)platform_file_mode_set(path, mode);
    }
    return gone;
}

// what a walk hears of one path: a file, a folder before its entries, or a folder after them
#define ARTO_WALK_FILE 0u
#define ARTO_WALK_FOLDER 1u
#define ARTO_WALK_LEFT 2u

typedef struct ArtoWalk ArtoWalk;

// The call of a walk on each path below its folder. On a folder before its entries, it gives 1 where the walk goes
// into the folder
typedef int (*ArtoWalkEach)(ArtoWalk *walk, unsigned int event);

// A walk of a folder. `path` holds the path of the entry that the walk hears. Each name goes after the folder of the
// start, with a slash before it. A walk reads one entry at a time, and so it keeps no list of the tree
struct ArtoWalk
{
    char path[ENTRY_PATH_CAPACITY];
    unsigned long long length;
    // the length of the folder where the walk starts, before the slash of its first entry
    unsigned long long root;
    ArtoWalkEach each;
    void *context;
    // the entries that the walk heard, and 1 where the folder of the last left event gave no entry
    unsigned long long heard;
    int empty;
    // 1 where a path did not fit or a folder did not list
    int failed;
};

static void arto_walk_heard(void *context, const char *name, int folder)
{
    ArtoWalk *const walk = (ArtoWalk *)context;
    const unsigned long long length = walk->length;
    const unsigned long long name_length = arto_length(name);
    walk->heard += 1ULL;
    if ((length + 1ULL + name_length) >= EMBED_SIZEOF(walk->path))
    {
        walk->failed = 1;
        return;
    }
    walk->path[length] = '/';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &walk->path[length + 1ULL], .src = name,
               .bytes = (embed_word)name_length + 1u);
    walk->length = length + 1ULL + name_length;
    if (folder == 0)
    {
        (void)walk->each(walk, ARTO_WALK_FILE);
    }
    else if (walk->each(walk, ARTO_WALK_FOLDER) != 0)
    {
        const unsigned long long before = walk->heard;
        walk->failed |= (platform_folder_listed(walk->path, arto_walk_heard, walk) == 0) ? 1 : 0;
        walk->empty = (walk->heard == before) ? 1 : 0;
        (void)walk->each(walk, ARTO_WALK_LEFT);
    }
    walk->length = length;
    walk->path[length] = '\0';
}

// The walk of the folder at `folder`, each path below it handed to `each` with `context`, in the order that the
// system lists them. 1, or 0 where a path did not fit or a folder did not list
static int arto_walked(ArtoWalk *walk, const char *folder, ArtoWalkEach each, void *context)
{
    // a folder's path may end in separators, and the names go after one slash
    const char separators[3] = {'/', platform_separator()[0], '\0'};
    const embed_word given = arto_length(folder);
    const embed_word trailing =
        EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = folder, .cap = given, .other = separators);
    const embed_word length = ((given - trailing) != 0u) ? (given - trailing) : given;
    if (length >= EMBED_SIZEOF(walk->path))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->path, .src = folder, .bytes = length);
    walk->path[length] = '\0';
    walk->length = length;
    walk->root = length;
    walk->each = each;
    walk->context = context;
    walk->heard = 0ULL;
    walk->empty = 0;
    walk->failed = (platform_folder_listed(walk->path, arto_walk_heard, walk) == 0) ? 1 : 0;
    return walk->failed == 0;
}

// One file of a parent, as entry_parent_listed hears it. It holds the start of its name in the text of the names, and
// the length of the name. It also holds the file's bytes, and 1 once a file of the source matches it
typedef struct
{
    unsigned long long name_at;
    unsigned long long name_length;
    unsigned long long bytes;
    unsigned long long crc;
    unsigned long long matched;
} ArtoParentFile;

// The files of a parent. The pass of the count leaves `files` EMBED_NULL, and counts the files and the bytes of
// their names. The pass of the fill writes them into the cells that the counts sized
typedef struct
{
    ArtoParentFile *files;
    char *names;
    unsigned long long count;
    unsigned long long name_bytes;
    unsigned long long capacity;
    unsigned long long name_capacity;
} ArtoParentList;

static int arto_parent_heard(void *context, const char *name, unsigned long long name_length, unsigned long long bytes,
                             unsigned long long crc)
{
    ArtoParentList *const list = (ArtoParentList *)context;
    if (list->files != EMBED_NULL)
    {
        // the pass of the fill hears only the files that the pass of the count heard
        if ((list->count >= list->capacity) || ((list->name_bytes + name_length) > list->name_capacity))
        {
            return 0;
        }
        ArtoParentFile *const file = &list->files[list->count];
        file->name_at = list->name_bytes;
        file->name_length = name_length;
        file->bytes = bytes;
        file->crc = crc;
        file->matched = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &list->names[list->name_bytes], .src = name,
                   .bytes = (embed_word)name_length);
    }
    list->count += 1ULL;
    list->name_bytes += name_length;
    return 1;
}

// the text of the names that the order of the files reads, for the sort and the search
static const char *s_arto_sorting = EMBED_NULL;

// Two names in the order of their bytes. A name comes before each longer name that starts with it
static int arto_names_ordered(const char *left, unsigned long long left_length, const char *right,
                              unsigned long long right_length)
{
    const unsigned long long shorter = (left_length < right_length) ? left_length : right_length;
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = (embed_word)shorter);
    if (order != 0)
    {
        return (order < 0) ? -1 : 1;
    }
    return (left_length < right_length) ? -1 : ((left_length > right_length) ? 1 : 0);
}

// Two names in the order of their bytes, with each capital letter of ASCII as its small one
static int arto_names_folded(const char *left, unsigned long long left_length, const char *right,
                             unsigned long long right_length)
{
    const embed_word shorter = (embed_word)((left_length < right_length) ? left_length : right_length);
    const embed_word at =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = left, .other = right, .cap = shorter, .ci = EMBED_TRUE);
    if (at < shorter)
    {
        // Explicit casts read each byte as a number from 0 to 255
        const unsigned int one = (unsigned char)left[at];
        const unsigned int other = (unsigned char)right[at];
        const unsigned int one_small = ((one >= 'A') && (one <= 'Z')) ? (one + 32u) : one;
        const unsigned int other_small = ((other >= 'A') && (other <= 'Z')) ? (other + 32u) : other;
        return (one_small < other_small) ? -1 : 1;
    }
    return (left_length < right_length) ? -1 : ((left_length > right_length) ? 1 : 0);
}

static int arto_files_ordered(const void *left, const void *right)
{
    const ArtoParentFile *const one = (const ArtoParentFile *)left;
    const ArtoParentFile *const other = (const ArtoParentFile *)right;
    return arto_names_ordered(&s_arto_sorting[one->name_at], one->name_length, &s_arto_sorting[other->name_at],
                              other->name_length);
}

static int arto_files_folded(const void *left, const void *right)
{
    const ArtoParentFile *const one = (const ArtoParentFile *)left;
    const ArtoParentFile *const other = (const ArtoParentFile *)right;
    return arto_names_folded(&s_arto_sorting[one->name_at], one->name_length, &s_arto_sorting[other->name_at],
                             other->name_length);
}

// the key of a search of the files: a name and its length
typedef struct
{
    const char *name;
    unsigned long long length;
} ArtoName;

static int arto_file_found(const void *key, const void *element)
{
    const ArtoName *const name = (const ArtoName *)key;
    const ArtoParentFile *const file = (const ArtoParentFile *)element;
    return arto_names_ordered(name->name, name->length, &s_arto_sorting[file->name_at], file->name_length);
}

static void arto_parent_released(ArtoParentList *list)
{
    platform_cell_released(list->names, platform_place_g_program_owner);
    platform_cell_released(list->files, platform_place_g_program_owner);
    list->names = EMBED_NULL;
    list->files = EMBED_NULL;
}

// The files of the parent of `crystal`, in the order of their names, into `list`. 1, or 0 where the bridge did not
// list them. arto_parent_released gives the cells back
static int arto_parent_read(const char *crystal, ArtoParentList *list)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = list, .bytes = EMBED_SIZEOF(*list), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (entry_parent_listed(crystal, arto_parent_heard, list, &error) == 0)
    {
        return 0;
    }
    const unsigned long long count = list->count;
    const unsigned long long name_bytes = list->name_bytes;
    // the files and their names live until the source goes or stays, within the call of one compress: cells of the
    // temporary tier
    list->files = (ArtoParentFile *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(ArtoParentFile),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    list->names = (char *)platform_cell_taken((embed_word)name_bytes + 1u, platform_place_g_program_owner,
                                              PLATFORM_TIER_TEMPORARY);
    list->capacity = count;
    list->name_capacity = name_bytes;
    list->count = 0ULL;
    list->name_bytes = 0ULL;
    int ok = (list->files != EMBED_NULL) && (list->names != EMBED_NULL) &&
             (entry_parent_listed(crystal, arto_parent_heard, list, &error) != 0) && (list->count == count);
    if (ok && (count > 1ULL))
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const room = platform_cell_taken((embed_word)count * EMBED_SIZEOF(ArtoParentFile),
                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        s_arto_sorting = list->names;
        ok = (room != EMBED_NULL) &&
             (EMBED_CALL(memor.sort, MemoriaCfg, .dst = list->files, .bytes = EMBED_SIZEOF(ArtoParentFile),
                         .scratch = room, .count = (embed_word)count, .order = arto_files_ordered) != 0);
        platform_cell_released(room, platform_place_g_program_owner);
    }
    if (ok == 0)
    {
        arto_parent_released(list);
    }
    return ok;
}

// The bytes that one step of the second read of a source takes, few enough for a small -M
#define ARTO_AGAIN_BYTES (64ULL << 10u)

// 1 where the file at `path`, read again from the device, holds the bytes of `file`. The construction set of the crystal
// on the device holds their CRC-32. The first read of the source gave that CRC-32 and the samples, and a fault in that
// read is thus in both. Only a second read shows it. The read goes past the cache of the system, which can hold the
// bytes of the first one
static int arto_file_again(const char *path, const ArtoParentFile *file)
{
    // the room of one step goes back as the call ends: a cell of the temporary tier
    const unsigned long long room = (file->bytes < ARTO_AGAIN_BYTES) ? file->bytes : ARTO_AGAIN_BYTES;
    unsigned char *const cell = (unsigned char *)platform_cell_taken(
        (embed_word)room + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = cell != EMBED_NULL;
    // the CRC-32 of no bytes is 0
    unsigned long long crc = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < file->bytes);)
    {
        const unsigned long long left = file->bytes - at;
        const unsigned long long step = (left < room) ? left : room;
        unsigned long long got = 0ULL;
        ok = platform_file_read_uncached(path, at, cell, step, &got) && (got == step);
        crc = ok ? zip_crc32_continue(crc, cell, step) : crc;
        at += step;
    }
    platform_cell_released(cell, platform_place_g_program_owner);
    return ok && (crc == file->crc);
}

// The check of a folder against the files of its parent, and then the removal of the files that matched
typedef struct
{
    ArtoParentList *list;
    unsigned long long matched;
    // 1 where a file of the folder is no file of the parent, or a folder holds nothing or is a link
    int differs;
    // 1 for the walk of the removal, and the paths that did not go
    int removing;
    unsigned long long stayed;
} ArtoSourceCheck;

// the file of the parent of the name of the walk's path under its start, or EMBED_NULL where none has it
static ArtoParentFile *arto_file_of(const ArtoWalk *walk, ArtoParentList *list)
{
    const ArtoName key = {&walk->path[walk->root + 1ULL], walk->length - walk->root - 1ULL};
    s_arto_sorting = list->names;
    const ArtoParentFile *const found = (const ArtoParentFile *)platform_sorted_found(
        &key, list->files, (embed_word)list->count, EMBED_SIZEOF(ArtoParentFile), arto_file_found);
    // the search gives an element of the files or EMBED_NULL, and its index thus lies within them
    return (found != EMBED_NULL) ? &list->files[found - list->files] : EMBED_NULL;
}

static int arto_source_heard(ArtoWalk *walk, unsigned int event)
{
    ArtoSourceCheck *const check = (ArtoSourceCheck *)walk->context;
    if (event == ARTO_WALK_FOLDER)
    {
        // A link to a folder lists as a folder. A walk into it reaches files outside the source, and so it stays
        const int linked = platform_path_linked(walk->path);
        check->differs |= linked;
        return (linked == 0) ? 1 : 0;
    }
    if (event == ARTO_WALK_LEFT)
    {
        if (check->removing != 0)
        {
            check->stayed += platform_folder_removed(walk->path) ? 0ULL : 1ULL;
        }
        else
        {
            // no parent writes a folder that holds nothing, and so the source differs from its parent
            check->differs |= walk->empty;
        }
        return 1;
    }
    ArtoParentFile *const file = arto_file_of(walk, check->list);
    if (check->removing != 0)
    {
        // only a file that the check matched goes
        const int gone = (file != EMBED_NULL) && (file->matched != 0ULL) && arto_file_gone(walk->path);
        check->stayed += gone ? 0ULL : 1ULL;
        return 1;
    }
    unsigned long long bytes = 0ULL;
    const int same = (file != EMBED_NULL) && (file->matched == 0ULL) && (platform_path_linked(walk->path) == 0) &&
                     platform_file_size(walk->path, &bytes) && (bytes == file->bytes) &&
                     arto_file_again(walk->path, file);
    if (same)
    {
        file->matched = 1ULL;
        check->matched += 1ULL;
    }
    check->differs |= (same == 0) ? 1 : 0;
    return 1;
}

// A note where two files of the source at `source` have names that differ in case alone. The call puts the files of
// `list` in another order, and so it comes after each search of them
static void arto_case_said(const char *source, ArtoParentList *list)
{
    // the room of the sort goes back as the sort ends: a cell of the temporary tier
    void *const room = platform_cell_taken((embed_word)(list->count + 1ULL) * EMBED_SIZEOF(ArtoParentFile),
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    s_arto_sorting = list->names;
    const int sorted = (room != EMBED_NULL) && (list->count > 1ULL) &&
                       (EMBED_CALL(memor.sort, MemoriaCfg, .dst = list->files, .bytes = EMBED_SIZEOF(ArtoParentFile),
                                   .scratch = room, .count = (embed_word)list->count, .order = arto_files_folded) != 0);
    platform_cell_released(room, platform_place_g_program_owner);
    int met = 0;
    for (unsigned long long file = 1ULL; sorted && !met && (file < list->count); file += 1ULL)
    {
        const ArtoParentFile *const one = &list->files[file - 1ULL];
        const ArtoParentFile *const other = &list->files[file];
        met = arto_files_folded(one, other) == 0;
        if (met)
        {
            char said[ARTO_LINE_BYTES];
            VerbaLinea told = mmgr_line_over(said, EMBED_SIZEOF(said));
            mmgr_line_put(&told, "arto: ");
            mmgr_line_put(&told, source);
            mmgr_line_put(&told, ": ");
            (void)mmgr_line_put_n(&told, &list->names[one->name_at], (embed_word)one->name_length);
            mmgr_line_put(&told, " and ");
            (void)mmgr_line_put_n(&told, &list->names[other->name_at], (embed_word)other->name_length);
            mmgr_line_put(&told, " differ in case alone. Windows and macOS take them as one file, and -d there gives "
                                 "no file back. Use -d on Linux\n");
            arto_say(1, &told);
        }
    }
}

// The source at `source` removed, where the parent of the crystal at `crystal` is all of the source. The bridge wrote
// that parent again byte for byte before this call. A file goes where the parent is that one file, of its name and its
// bytes. A folder goes where its files and the parent's files are the same, of the same bytes. A source with a link in
// it stays. The answer is EMBED_NULL where the source went, else the reason that it stays
static const char *arto_source_removed(const char *source, const char *crystal)
{
    ArtoParentList list;
    if (arto_parent_read(crystal, &list) == 0)
    {
        return "its parent's files did not list";
    }
    const char *why = EMBED_NULL;
    if (platform_path_linked(source))
    {
        why = "it is a link";
    }
    else if (platform_folder_is(source) == 0)
    {
        const char *const base = arto_base(source);
        unsigned long long bytes = 0ULL;
        const int whole = (list.count == 1ULL) && platform_file_size(source, &bytes) &&
                          (bytes == list.files[0].bytes) &&
                          (arto_names_ordered(list.names, list.files[0].name_length, base, arto_length(base)) == 0);
        why = (whole == 0) ? "its parent is not the whole file"
              : (arto_file_again(source, &list.files[0]) == 0)
                  ? "its bytes, read again from the device, are not those of the crystal. Run -t on the crystal, and "
                    "compress the source again"
              : (arto_file_gone(source) == 0) ? "the system did not remove it"
                                              : EMBED_NULL;
    }
    else
    {
        // the walk holds a path's bytes, and so it takes a cell of the temporary tier for the call
        ArtoWalk *const walk = (ArtoWalk *)platform_cell_cleared(
            1u, EMBED_SIZEOF(ArtoWalk), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ArtoSourceCheck check = {&list, 0ULL, 0, 0, 0ULL};
        const int whole = (walk != EMBED_NULL) && arto_walked(walk, source, arto_source_heard, &check) &&
                          (check.differs == 0) && (check.matched == list.count);
        check.removing = 1;
        const int gone = whole && arto_walked(walk, source, arto_source_heard, &check) && (check.stayed == 0ULL) &&
                         platform_folder_removed(source);
        why = (whole == 0)  ? "its files, read again from the device, are not those of its parent"
              : (gone == 0) ? "the system did not remove each of its files"
                            : EMBED_NULL;
        platform_cell_released(walk, platform_place_g_program_owner);
        if (why == EMBED_NULL)
        {
            arto_case_said(source, &list);
        }
    }
    arto_parent_released(&list);
    return why;
}

static int arto_compress(const ArtoArgs *args, const char *source)
{
    char crystal[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // A parent is a file, or a folder that is one store, as zarr keeps its chunks. The read finds the source's format,
    // and refuses a folder that holds none it reads
    if (!entry_exists(source))
    {
        arto_failed(source, "no such file or store", &error);
        return 0;
    }
    // a store's path may end in slashes, and its crystal then belongs beside the store and not inside it
    char stem[ENTRY_PATH_CAPACITY];
    unsigned long long stem_length = arto_length(source);
    while ((stem_length > 1ULL) && (source[stem_length - 1ULL] == '/'))
    {
        stem_length -= 1ULL;
    }
    if (stem_length >= EMBED_SIZEOF(stem))
    {
        arto_failed(source, "the crystal's path is too long", &error);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stem, .src = source, .bytes = (embed_word)stem_length);
    stem[stem_length] = '\0';
    // A parent of many images goes into a shard, a crystal for each image. An image over the memory budget goes into
    // one too, a crystal for each tile. A member names one image, and its crystal thus stands alone
    const unsigned long long lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    unsigned long long images = 0ULL;
    int tiled = 0;
    if ((args->member == EMBED_NULL) &&
        (entry_shard_images(source, args->axes, lanes_most, &images, &tiled, &error) == 0))
    {
        arto_failed(source, "its images were not counted", &error);
        return 0;
    }
    // A tile of a FITS or zarr image keeps the image's own axes, and an order of other axes has no tile to take it. A
    // TIFF grid takes the axes of -a (entry_shard_images)
    if ((tiled != 0) && (args->axes != EMBED_NULL) && (entry_parent_format(source) != KREP_PARENT_TIFF))
    {
        arto_failed(source, "-a takes no image tiled under -M", &error);
        return 0;
    }
    // A zarr store's files and a parquet file come back from their shard alone. A store of one image and a parquet
    // file of one leaf thus go into a shard too
    const unsigned int format = entry_parent_format(source);
    const int sharded = (images >= 2ULL) || (tiled != 0) ||
                        ((images != 0ULL) && ((format == KREP_PARENT_ZARR) || (format == KREP_PARENT_PARQUET)));
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(crystal, EMBED_SIZEOF(crystal), args->out, "")
                                                : arto_suffixed(crystal, EMBED_SIZEOF(crystal), stem,
                                                                sharded ? ENTRY_SHARD_SUFFIX : ENTRY_CRYSTAL_SUFFIX);
    if (named == 0)
    {
        arto_failed(source, "the crystal's path is too long", &error);
        return 0;
    }
    if (entry_exists(crystal) && (args->force == 0))
    {
        arto_failed(crystal, "exists; -f writes over it", &error);
        return 0;
    }
    unsigned int made = 0u;
    if (entry_directories_make(crystal, 0, &made) == 0)
    {
        arto_failed(crystal, "its folder was not made", &error);
        return 0;
    }
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    const EntryCrystalIngest ingest = {source,  args->member, args->axes, args->channel, crystal,
                                       &record, &error,       lanes_most, args->prefer};
    if ((sharded ? entry_shard_ingest(&ingest) : entry_crystal_ingest(&ingest)) == 0)
    {
        entry_directories_remove(crystal, 0, made);
        arto_failed(source, "not compressed", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, ": ");
    if (sharded)
    {
        mmgr_line_decimal(&line, images, 1u);
        mmgr_line_put(&line, (tiled != 0) ? " images in crystals of their tiles, of " : " crystals, one an image, of ");
    }
    mmgr_line_decimal(&line, record.crystal_bytes, 1u);
    mmgr_line_put(&line, " bytes of ");
    mmgr_line_decimal(&line, record.raw_bytes, 1u);
    if (record.construction_bytes != 0ULL)
    {
        mmgr_line_put(&line, ", and a construction set of ");
        mmgr_line_decimal(&line, record.construction_bytes, 1u);
        mmgr_line_put(&line, " bytes");
    }
    // the forms that the crystals kept: one form for a crystal, and each that a shard's crystals kept. Their names are
    // those of -P, in the order of the bits of EntryForm
    static const char *const kept_names[5] = {"words", "ranks", "flat", "bytes", "raw"};
    const unsigned long long forms = (record.forms != 0ULL) ? record.forms : (unsigned long long)ENTRY_FORM_WORDS;
    const char *join = ", as ";
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if ((forms & (1ULL << at)) != 0ULL)
        {
            mmgr_line_put(&line, join);
            mmgr_line_put(&line, kept_names[at]);
            join = " and as ";
        }
    }
    mmgr_line_put(&line, ", sealed, read back and rebuilt, root ");
    entry_signum_text(&line, &record.root);
    if (record.parent_members != 0ULL)
    {
        mmgr_line_put(&line, ", its parent's ");
        mmgr_line_decimal(&line, record.parent_members, 1u);
        mmgr_line_put(&line, " members written again byte for byte");
    }
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    // The crystal takes the source's modify time, and a file's mode too. A folder's mode is no file's. A store thus
    // gives its time alone
    arto_stamped(source, crystal, platform_folder_is(source) == 0);
    // A source goes only where the bridge wrote it again byte for byte. A member or a channel is a part of it
    const char *const kept = (args->keep != 0)                 ? "-k keeps it"
                             : (args->member != EMBED_NULL)    ? "-m names a part of it"
                             : (args->channeled != 0)          ? "-n names a part of it"
                             : (record.parent_members == 0ULL) ? "its format has no bridge"
                                                               : EMBED_NULL;
    const char *const why = (kept == EMBED_NULL) ? arto_source_removed(source, crystal) : EMBED_NULL;
    // A source that the rules above keep stays with no word but under -v. One that should go and stays has a word
    if ((why != EMBED_NULL) || (args->verbose != 0))
    {
        char said[ARTO_LINE_BYTES];
        VerbaLinea told = mmgr_line_over(said, EMBED_SIZEOF(said));
        mmgr_line_put(&told, "arto: ");
        mmgr_line_put(&told, source);
        mmgr_line_put(&told, ((kept == EMBED_NULL) && (why == EMBED_NULL)) ? ": removed" : ": kept, since ");
        mmgr_line_put(&told, (kept != EMBED_NULL) ? kept : ((why != EMBED_NULL) ? why : ""));
        mmgr_line_ch(&told, '\n');
        arto_say(1, &told);
    }
    return 1;
}

// The crystal whose time and mode each file of its parent takes, and the folder that the files went under
typedef struct
{
    const char *crystal;
    const char *folder;
} ArtoRestore;

static int arto_file_restored(void *context, const char *name, unsigned long long name_length, unsigned long long bytes,
                              unsigned long long crc)
{
    (void)bytes;
    (void)crc;
    const ArtoRestore *const restore = (const ArtoRestore *)context;
    char path[ENTRY_PATH_CAPACITY];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, restore->folder);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_put_n(&line, name, (embed_word)name_length);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    // a path that does not fit names no file that the bridge wrote, and so it keeps its own time
    if (formed)
    {
        arto_stamped(restore->crystal, path, 1);
    }
    return 1;
}

// Each file that the bridge wrote from `crystal` under `folder` takes the crystal's modify time and its mode, which the
// crystal took from its source
static void arto_parent_restored(const char *crystal, const char *folder)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    ArtoRestore restore = {crystal, folder};
    (void)entry_parent_listed(crystal, arto_file_restored, &restore, &error);
}

// the words for the writes on top of a shard's crystals, where it has any
static void arto_changes_said(VerbaLinea *line, unsigned long long changes)
{
    if (changes != 0ULL)
    {
        mmgr_line_put(line, ", with ");
        mmgr_line_decimal(line, changes, 1u);
        mmgr_line_put(line, (changes == 1ULL) ? " write on top" : " writes on top");
    }
}

static int arto_decompress(const ArtoArgs *args, const char *crystal)
{
    char folder[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(folder, EMBED_SIZEOF(folder), args->out, "")
                                                : arto_suffixed(folder, EMBED_SIZEOF(folder), crystal, ".parent");
    if (named == 0)
    {
        arto_failed(crystal, "the folder's path is too long", &error);
        return 0;
    }
    EngineView view;
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    if (entry_is_shard(crystal))
    {
        if (entry_shard_filed(crystal, folder, EMBED_NULL, args->memory / ENTRY_TILE_LANE_BYTES, &record, &error) == 0)
        {
            arto_failed(crystal, "its parent was not written from its crystals", &error);
            return 0;
        }
        char said[ARTO_LINE_BYTES];
        VerbaLinea told = mmgr_line_over(said, EMBED_SIZEOF(said));
        mmgr_line_put(&told, folder);
        mmgr_line_put(&told, ": the parent written again from every crystal, checked against its CRC-32 and size");
        arto_changes_said(&told, entry_changes_counted(crystal));
        mmgr_line_ch(&told, '\n');
        arto_say(0, &told);
        arto_parent_restored(crystal, folder);
        return 1;
    }
    int loaded = 0;
    if (entry_view_opened(crystal, &view, &record, &loaded, &error) == 0)
    {
        arto_failed(crystal, (loaded == 0) ? "did not load against its seal" : "its parent has no shape", &error);
        return 0;
    }
    if (!entry_parent_bridged(&view.parent, &view.side))
    {
        engine_view_release(&view);
        arto_failed(crystal, "its parent's format has no bridge yet", &error);
        return 0;
    }
    const int filed = entry_parent_filed(&view, folder, EMBED_NULL, &error);
    engine_view_release(&view);
    if (filed == 0)
    {
        arto_failed(crystal, "its parent was not written", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, ": the parent written again, each member checked against its CRC-32 and size\n");
    arto_say(0, &line);
    arto_parent_restored(crystal, folder);
    return 1;
}

// The line of the table of -t for a crystal that failed its check. The line of the failure on the error stream says
// more of it
static int arto_test_failed(const char *crystal)
{
    if (s_arto_tsv != 0)
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, crystal);
        mmgr_line_put(&line, "\tfail\t\n");
        arto_say(0, &line);
    }
    return 0;
}

// The crystal or shard at `crystal` checked against its seals. A shard's grid loads in batches under `lanes_most`
static int arto_test(const char *crystal, unsigned long long lanes_most)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    unsigned short *volume = EMBED_NULL;
    EngineSignum root;
    // the members ask for the construction set beside the crystal, and so the check covers the pair
    EngineSideBytes side;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &side, .bytes = EMBED_SIZEOF(side), .val = 0);
    // a shard's crystals share one construction set, and so its check writes the parent again in memory too
    const int sharded = entry_is_shard(crystal);
    if (sharded)
    {
        if (entry_shard_filed(crystal, EMBED_NULL, EMBED_NULL, lanes_most, &record, &error) == 0)
        {
            arto_failed(crystal, "did not verify against its seals and its parent", &error);
            return arto_test_failed(crystal);
        }
        root = record.root;
    }
    else if (entry_crystal_loaded(crystal, &head, &volume, &root, &side, &record, &error) == 0)
    {
        arto_failed(crystal, "did not verify against its seal", &error);
        return arto_test_failed(crystal);
    }
    engine_side_release(&side);
    platform_cell_released(volume, platform_place_g_program_owner);
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, (s_arto_tsv != 0) ? "\tpass\t" : ": every root of its seal verifies, root ");
    entry_signum_text(&line, &root);
    if (s_arto_tsv == 0)
    {
        arto_changes_said(&line, sharded ? entry_changes_counted(crystal) : 0ULL);
    }
    mmgr_line_ch(&line, '\n');
    arto_say(0, &line);
    return 1;
}

// The words of a crystal in a line of -l: its lanes on the four axes, its bytes, the bytes of the lanes, its root.
// Under --tsv each is a column after a tab, after the kind of the part
static void arto_crystal_said(VerbaLinea *line, const unsigned long long extent[4], unsigned long long bytes,
                              const EngineSignum *root)
{
    if (s_arto_tsv != 0)
    {
        mmgr_line_put(line, "crystal");
    }
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        mmgr_line_put(line, (s_arto_tsv != 0) ? "\t" : ((axis != 0u) ? " x " : ""));
        mmgr_line_decimal(line, extent[axis], 1u);
    }
    mmgr_line_put(line, (s_arto_tsv != 0) ? "\t" : " lanes, ");
    mmgr_line_decimal(line, bytes, 1u);
    mmgr_line_put(line, (s_arto_tsv != 0) ? "\t" : " bytes of ");
    mmgr_line_decimal(line, entry_lanes(extent) * 2ULL, 1u);
    mmgr_line_put(line, (s_arto_tsv != 0) ? "\t" : ", root ");
    entry_signum_text(line, root);
    mmgr_line_ch(line, '\n');
}

// a line for each part of the shard at `shard`: each crystal's lanes, bytes and root, then the construction set's bytes
static int arto_shard_list(const char *shard)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long count = 0ULL;
    int ok = krep_shard_indexed(shard, EMBED_NULL, EMBED_NULL, 0ULL, &count, &error) != 0;
    // the parts and each crystal's bytes end with this call: cells of the temporary tier
    KrepShardPart *const parts =
        ok ? (KrepShardPart *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(KrepShardPart),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    unsigned long long indexed = 0ULL;
    // the first crystal reads against a base of all 0, and each later one against the first one's words (kcr.h)
    unsigned long long base[KREP_CRYSTAL_HEAD_WORDS] = {0ULL};
    int based = 0;
    ok = ok && (parts != EMBED_NULL) && (krep_shard_indexed(shard, EMBED_NULL, parts, count, &indexed, &error) != 0) &&
         (indexed == count);
    for (unsigned long long part = 0ULL; ok && (part < count); part += 1ULL)
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, shard);
        mmgr_line_put(&line, (s_arto_tsv != 0) ? "\t" : " part ");
        mmgr_line_decimal(&line, part, 1u);
        mmgr_line_put(&line, (s_arto_tsv != 0) ? "\t" : ": ");
        if (parts[part].kind == KSH_PART_CRYSTAL)
        {
            EngineStream head;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
            EngineSeal seal;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &seal, .bytes = EMBED_SIZEOF(seal), .val = 0);
            // one crystal's bytes at a time, from the disk; the parse copies what it keeps
            unsigned char *const bytes = (unsigned char *)platform_cell_taken(
                (embed_word)parts[part].count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            KrepFileRead crystal = {.bytes = bytes, .size = parts[part].count};
            ok = (bytes != EMBED_NULL) && (krep_shard_part_read(shard, &parts[part], bytes, &error) != 0) &&
                 (krep_crystal_parse(&crystal, &head, &seal, base, &error) != 0);
            if (ok && !based)
            {
                krep_crystal_words(&head, base);
                based = 1;
            }
            platform_cell_released(bytes, platform_place_g_program_owner);
            arto_crystal_said(&line, head.extent, parts[part].count, &seal.roots[ENGINE_SEAL_SAMPLE]);
            krep_crystal_release(&head);
            krep_seal_release(&seal);
        }
        else
        {
            const int set = parts[part].kind == KSH_PART_CONSTRUCTION;
            mmgr_line_put(&line, (s_arto_tsv != 0) ? (set ? "construction\t\t\t\t\t" : "write\t\t\t\t\t")
                                                   : (set ? "the construction set, " : "a write on top, "));
            mmgr_line_decimal(&line, parts[part].count, 1u);
            mmgr_line_put(&line, (s_arto_tsv != 0) ? "\t\t\n" : " bytes\n");
        }
        // a part that did not read gives no line, and the failure below names the shard
        if (ok)
        {
            arto_say(0, &line);
        }
    }
    platform_cell_released(parts, platform_place_g_program_owner);
    if (ok == 0)
    {
        arto_failed(shard, "its parts did not read", &error);
    }
    return ok;
}

static int arto_list(const char *crystal)
{
    if (entry_is_shard(crystal))
    {
        return arto_shard_list(crystal);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineStream head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    EngineSignum root;
    unsigned long long bytes = 0ULL;
    if ((krep_crystal_head(crystal, &head, &root, &error) == 0) || (platform_file_size(crystal, &bytes) == 0))
    {
        arto_failed(crystal, "its head did not read", &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, crystal);
    mmgr_line_put(&line, (s_arto_tsv != 0) ? "\t\t" : ": ");
    arto_crystal_said(&line, head.extent, bytes, &root);
    arto_say(0, &line);
    return 1;
}

// 1 where a seal (.ksg) lies beside the shard. It covers the whole shard, and one byte more in the shard breaks it. The
// answer is 1 too where the path of the seal does not fit
static int arto_sealed(const char *shard)
{
    char seal[ENTRY_PATH_CAPACITY];
    return !arto_suffixed(seal, EMBED_SIZEOF(seal), shard, KSG_SUFFIX) || entry_exists(seal);
}

// the folder of a pack beside its shard, which holds the files with every write in them, and the new shard beside it
#define ARTO_PACK_FILES ".unpacked"
#define ARTO_PACK_SHARD ".packing"

// the path of the first file of a shard under the folder of its pack
typedef struct
{
    const char *folder;
    char path[ENTRY_PATH_CAPACITY];
    unsigned long long files;
    EngineError *error;
} ArtoPackFile;

static int arto_pack_heard(void *context, const char *name, unsigned long long name_length, unsigned long long bytes,
                           unsigned long long crc)
{
    ArtoPackFile *const file = (ArtoPackFile *)context;
    (void)bytes;
    (void)crc;
    file->files += 1ULL;
    return (file->files != 1ULL) ||
           entry_member_path(file->folder, name, name_length, file->path, EMBED_SIZEOF(file->path), file->error);
}

// the removal of the folder that the pack made, each file and each folder under it
static int arto_pack_gone(ArtoWalk *walk, unsigned int event)
{
    if (event == ARTO_WALK_FILE)
    {
        (void)arto_file_gone(walk->path);
    }
    else if (event == ARTO_WALK_LEFT)
    {
        (void)platform_folder_removed(walk->path);
    }
    return 1;
}

static void arto_pack_cleared(const char *folder)
{
    // the walk holds a path's bytes, and so it takes a cell of the temporary tier for the call
    ArtoWalk *const walk = (ArtoWalk *)platform_cell_cleared(1u, EMBED_SIZEOF(ArtoWalk), platform_place_g_program_owner,
                                                             PLATFORM_TIER_TEMPORARY);
    if ((walk != EMBED_NULL) && platform_folder_is(folder))
    {
        (void)arto_walked(walk, folder, arto_pack_gone, EMBED_NULL);
        (void)platform_folder_removed(folder);
    }
    platform_cell_released(walk, platform_place_g_program_owner);
}

// The files of the shard compressed again with its writes in them. `folder` and `packed` are new paths beside the
// shard. EMBED_NULL where the new shard is whole at `packed` and gave each file back, else the reason
static const char *arto_pack_made(const ArtoArgs *args, const char *shard, const char *folder, const char *packed,
                                  EngineError *error)
{
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    ArtoPackFile file;
    file.folder = folder;
    file.path[0] = '\0';
    file.files = 0ULL;
    file.error = error;
    if ((entry_shard_filed(shard, folder, EMBED_NULL, args->memory / ENTRY_TILE_LANE_BYTES, &record, error) == 0) ||
        (entry_parent_listed(shard, arto_pack_heard, &file, error) == 0))
    {
        return "its files did not come back with their writes";
    }
    // A store is the folder itself, and any other parent is its one file. The compress removes the files only after the
    // new shard gave each of them back byte for byte
    const char *const source = (entry_parent_format(folder) == KREP_PARENT_ZARR) ? folder : file.path;
    ArtoArgs inner = *args;
    inner.mode = ARTO_COMPRESS;
    inner.out = packed;
    inner.keep = 0;
    // the pack says one line of its own, and the compress inside it none
    const int quiet = s_arto_quiet;
    s_arto_quiet = 1;
    const int compressed = arto_compress(&inner, source);
    s_arto_quiet = quiet;
    if (compressed == 0)
    {
        return "its files with their writes did not compress";
    }
    if (entry_exists(source))
    {
        return "its files with their writes have no way back from a crystal";
    }
    return entry_is_shard(packed) ? EMBED_NULL
                                  : "its files fit one crystal; the -M of the first compress gives a shard";
}

// The writes on top of the shard at `shard` packed into new crystals. The shard stays as it is until the new one
// passes its checks, and one move then replaces it
static int arto_pack(const ArtoArgs *args, const char *shard)
{
    char folder[ENTRY_PATH_CAPACITY];
    char packed[ENTRY_PATH_CAPACITY];
    char construction[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    long long lock = -1LL;
    if ((entry_is_shard(shard) == 0) || (args->out != EMBED_NULL) || (args->sealed != 0))
    {
        arto_failed(shard, "--pack takes a shard (.ksh), with no -o and no -s", &error);
        return 0;
    }
    if (arto_sealed(shard))
    {
        arto_failed(shard, "it has a seal (.ksg) beside it, which a pack would break", &error);
        return 0;
    }
    if (!arto_suffixed(folder, EMBED_SIZEOF(folder), shard, ARTO_PACK_FILES) ||
        !arto_suffixed(packed, EMBED_SIZEOF(packed), shard, ARTO_PACK_SHARD) || entry_exists(folder) ||
        entry_exists(packed))
    {
        arto_failed(shard,
                    "its path is too long, or a pack that stopped left " ARTO_PACK_FILES " or " ARTO_PACK_SHARD
                    " beside it",
                    &error);
        return 0;
    }
    // no mount writes to the shard while the pack reads it
    if (platform_file_locked(shard, &lock) == 0)
    {
        arto_failed(shard, "another program writes to it", &error);
        return 0;
    }
    EntryParts parts;
    int ok = entry_parts_read(shard, &parts, &error);
    const unsigned long long changes = ok ? (parts.count - parts.set - 1ULL) : 0ULL;
    if (ok)
    {
        entry_parts_given(&parts);
    }
    const char *why = ok ? EMBED_NULL : "its parts did not read";
    unsigned long long before = 0ULL;
    unsigned long long after = 0ULL;
    if (ok && (changes != 0ULL))
    {
        why = arto_pack_made(args, shard, folder, packed, &error);
        arto_stamped(shard, packed, 1);
        (void)platform_file_size(shard, &before);
        (void)platform_file_size(packed, &after);
        why = ((why == EMBED_NULL) && (platform_file_placed(packed, shard) == 0))
                  ? "the new shard did not take its place"
                  : why;
        ok = why == EMBED_NULL;
        // a pack that failed leaves the shard alone beside its folder
        if ((ok == 0) && entry_exists(packed))
        {
            (void)arto_file_gone(packed);
        }
        if ((ok == 0) && krep_construction_path(construction, EMBED_SIZEOF(construction), packed) &&
            entry_exists(construction))
        {
            (void)arto_file_gone(construction);
        }
        arto_pack_cleared(folder);
    }
    platform_file_unlocked(lock);
    if (ok == 0)
    {
        arto_failed(shard, why, &error);
        return 0;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, shard);
    if (changes == 0ULL)
    {
        mmgr_line_put(&line, ": no writes on top, and nothing to pack\n");
    }
    else
    {
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, changes, 1u);
        mmgr_line_put(&line, " writes packed, ");
        mmgr_line_decimal(&line, after, 1u);
        mmgr_line_put(&line, " bytes of ");
        mmgr_line_decimal(&line, before, 1u);
        mmgr_line_put(&line, ", and each file came back byte for byte\n");
    }
    arto_say(0, &line);
    return 1;
}

// A mount (-F) shows each crystal's parent as files in a folder, as -d would write them. The bridge writes a parent
// into the cache only when a reader opens one of its files. A shard's bridge writes a piece at a time. A read thus
// waits for its own bytes alone, and the place of those bytes in the order of the pieces sets the wait. The bytes on
// the disk count by blocks, and a read answers once each block that it covers is whole
#define ARTO_MOUNT_BLOCK 65536ULL

// what the worker made of a crystal: none asked for it yet, a reader asked, the worker wrote its parent, or it failed
#define ARTO_CRYSTAL_IDLE 0u
#define ARTO_CRYSTAL_ASKED 1u
#define ARTO_CRYSTAL_WRITTEN 2u
#define ARTO_CRYSTAL_FAILED 3u

typedef struct
{
    const char *path;
    unsigned long long first;
    unsigned long long files;
    embed_atomic_u32 state;
    // 1 where the crystal has writes on top or takes them. A reader then waits until its files hold every write
    int changed;
} ArtoMountCrystal;

typedef struct
{
    unsigned long long crystal;
    // the bytes of the file as the bridge writes it, before any write on top
    unsigned long long bridged;
    // the bytes on the disk of each block, which the worker adds and the mount's thread reads
    embed_atomic_u32 *filled;
} ArtoMountFile;

// The mount and its worker. The mount's thread calls arto_mount_opened and arto_mount_read. The worker writes one
// parent at a time, in the order that readers asked for them. `taken` is the worker's alone, and a worker that
// starts after another ended reads it after the join
typedef struct
{
    PlatformMount mount;
    const char *cache;
    ArtoMountCrystal *crystals;
    unsigned long long crystal_count;
    PlatformMountFile *files;
    ArtoMountFile *held;
    unsigned long long file_count;
    char *names;
    unsigned long long names_used;
    unsigned long long names_capacity;
    // the crystal that the listing reads, and 1 where the listing only counts
    unsigned long long listing;
    int counting;
    unsigned long long *asked;
    embed_atomic_u64 asked_count;
    unsigned long long taken;
    // the crystal whose parent the worker writes, for the word of each piece
    unsigned long long bridging;
    // the budget in lanes, under which a shard's grid loads in batches
    unsigned long long lanes_most;
    embed_atomic_u32 working;
    embed_atomic_u32 stopping;
    PlatformWorker worker;
    int worker_started;
    // the signum of the last write on the shard that takes writes, which the next write needs
    EngineSignum last;
} ArtoMountCtx;

static ArtoMountCtx s_mount;

// `path` under the cache into `out`: the cache, a slash, then the path. 0 where it does not fit
static int arto_cached(const ArtoMountCtx *ctx, const char *path, char *out, embed_word capacity)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, ctx->cache);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, path);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    return formed;
}

// One file of the listed crystal: in the counting pass its count and the bytes of its path, else its place in the
// tree. Its path is the crystal's name with ".parent", as -d names the folder, then the member's name
static int arto_mount_listed(void *context, const char *name, unsigned long long name_length, unsigned long long bytes,
                             unsigned long long crc)
{
    (void)crc;
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const char *const base = arto_base(ctx->crystals[ctx->listing].path);
    const unsigned long long length = arto_length(base) + 8ULL + name_length + 1ULL;
    if (ctx->counting)
    {
        ctx->names_capacity += length;
        ctx->file_count += 1ULL;
        return 1;
    }
    const unsigned long long blocks = (bytes + ARTO_MOUNT_BLOCK - 1ULL) / ARTO_MOUNT_BLOCK;
    // the mount serves the file's blocks until it ends, and no call holds that life: the persistent tier
    embed_atomic_u32 *const filled = (embed_atomic_u32 *)platform_cell_cleared(
        (embed_word)((blocks != 0ULL) ? blocks : 1ULL), EMBED_SIZEOF(embed_atomic_u32), platform_place_g_program_owner,
        PLATFORM_TIER_PERSISTENT);
    if ((filled == EMBED_NULL) || ((ctx->names_used + length) > ctx->names_capacity))
    {
        platform_cell_released(filled, platform_place_g_program_owner);
        return 0;
    }
    char *const text = ctx->names + ctx->names_used;
    VerbaLinea line = mmgr_line_over(text, (embed_word)length);
    mmgr_line_put(&line, base);
    mmgr_line_put(&line, ".parent/");
    for (unsigned long long at = 0ULL; at < name_length; at += 1ULL)
    {
        mmgr_line_ch(&line, name[at]);
    }
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    ctx->names_used += length;
    ctx->files[ctx->file_count].path = text;
    ctx->files[ctx->file_count].bytes = bytes;
    ctx->held[ctx->file_count].crystal = ctx->listing;
    ctx->held[ctx->file_count].bridged = bytes;
    ctx->held[ctx->file_count].filled = filled;
    ctx->file_count += 1ULL;
    return formed;
}

// The word of the bridge: `count` bytes of the crystal's file `file` from `at` are on the disk. Each block that it
// fills wakes the mount, since a read that waits may need it. 0 stops the bridge as the mount ends
static int arto_mount_placed(void *context, unsigned long long file, unsigned long long at, unsigned long long count)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const ArtoMountCrystal *const crystal = &ctx->crystals[ctx->bridging];
    if ((file >= crystal->files) || (at > ctx->held[crystal->first + file].bridged) ||
        (count > (ctx->held[crystal->first + file].bridged - at)))
    {
        return 0;
    }
    const unsigned long long bytes = ctx->held[crystal->first + file].bridged;
    embed_atomic_u32 *const filled = ctx->held[crystal->first + file].filled;
    const unsigned long long end = at + count;
    int whole = 0;
    for (unsigned long long block = at / ARTO_MOUNT_BLOCK; (count != 0ULL) && ((block * ARTO_MOUNT_BLOCK) < end);
         block += 1ULL)
    {
        const unsigned long long from = (block * ARTO_MOUNT_BLOCK > at) ? (block * ARTO_MOUNT_BLOCK) : at;
        const unsigned long long block_end = (block + 1ULL) * ARTO_MOUNT_BLOCK;
        const unsigned long long to = (block_end < end) ? block_end : end;
        const unsigned long long size = ((block_end < bytes) ? block_end : bytes) - (block * ARTO_MOUNT_BLOCK);
        // a block holds 65536 bytes at most, which a 32-bit word holds
        const EmbedAtomicU32FetchAddCfg add = {&filled[block], (embed_u32)(to - from)};
        const unsigned long long before = embed_atomic_u32_fetch_add(&add);
        whole |= ((before + (to - from)) == size) ? 1 : 0;
    }
    if (whole)
    {
        platform_mount_woken(&ctx->mount);
    }
    const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
    return embed_atomic_u32_load(&stopping) == 0u;
}

// One crystal's parent written into the cache, the word of each piece to the mount as it lands
static void arto_mount_bridged(ArtoMountCtx *ctx, unsigned long long crystal)
{
    const char *const path = ctx->crystals[crystal].path;
    char folder[ENTRY_PATH_CAPACITY];
    char named[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = EMBED_SIZEOF(record), .val = 0);
    ctx->bridging = crystal;
    const EntryFileHeard heard = {arto_mount_placed, ctx};
    int ok = arto_suffixed(named, EMBED_SIZEOF(named), arto_base(path), ".parent") &&
             arto_cached(ctx, named, folder, EMBED_SIZEOF(folder));
    if (ok && entry_is_shard(path))
    {
        ok = entry_shard_filed(path, folder, &heard, ctx->lanes_most, &record, &error);
    }
    else if (ok)
    {
        EngineView view;
        int loaded = 0;
        ok = entry_view_opened(path, &view, &record, &loaded, &error);
        if (ok)
        {
            ok = entry_parent_filed(&view, folder, &heard, &error);
            engine_view_release(&view);
        }
    }
    const EmbedAtomicU32StoreCfg state = {&ctx->crystals[crystal].state,
                                          ok ? ARTO_CRYSTAL_WRITTEN : ARTO_CRYSTAL_FAILED};
    embed_atomic_u32_store(&state);
    // a read that waits on this crystal answers now, with its bytes or with an error
    platform_mount_woken(&ctx->mount);
    if (ok == 0)
    {
        const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
        arto_failed(path,
                    (embed_atomic_u32_load(&stopping) != 0u) ? "its parent stopped as the mount ended"
                                                             : "its parent was not written, and its reads fail",
                    &error);
        return;
    }
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, ": its parent written to ");
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, ", each file checked against its CRC-32 and size\n");
    arto_say(0, &line);
}

// The worker: each crystal that a reader asked for, in turn. It ends where none waits, and the mount's thread starts
// the next worker. The two swap `working` from 0 to 1, and so one of them alone goes on with a crystal asked late
static void arto_mount_work(void *context)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const EmbedAtomicU64LoadCfg asked = {&ctx->asked_count};
    const EmbedAtomicU32LoadCfg stopping = {&ctx->stopping};
    for (;;)
    {
        while ((ctx->taken < embed_atomic_u64_load(&asked)) && (embed_atomic_u32_load(&stopping) == 0u))
        {
            arto_mount_bridged(ctx, ctx->asked[ctx->taken]);
            ctx->taken += 1ULL;
        }
        const EmbedAtomicU32StoreCfg idle = {&ctx->working, 0u};
        embed_atomic_u32_store(&idle);
        unsigned int none = 0u;
        const EmbedAtomicU32SwapIfCfg again = {&ctx->working, (embed_u32 *)&none, 1u};
        if ((ctx->taken == embed_atomic_u64_load(&asked)) || (embed_atomic_u32_load(&stopping) != 0u) ||
            !embed_atomic_u32_swap_if(&again))
        {
            return;
        }
    }
}

// A reader opened a file of the crystal: the first open asks the worker for its parent. A crystal that failed refuses
// the open
static int arto_mount_opened(void *context, unsigned long long index)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const unsigned long long crystal = ctx->held[index].crystal;
    unsigned int idle = ARTO_CRYSTAL_IDLE;
    const EmbedAtomicU32SwapIfCfg ask = {&ctx->crystals[crystal].state, (embed_u32 *)&idle, ARTO_CRYSTAL_ASKED};
    if (embed_atomic_u32_swap_if(&ask))
    {
        const EmbedAtomicU64LoadCfg asked = {&ctx->asked_count};
        const unsigned long long count = embed_atomic_u64_load(&asked);
        ctx->asked[count] = crystal;
        const EmbedAtomicU64StoreCfg added = {&ctx->asked_count, count + 1ULL};
        embed_atomic_u64_store(&added);
        unsigned int none = 0u;
        const EmbedAtomicU32SwapIfCfg start = {&ctx->working, (embed_u32 *)&none, 1u};
        if (embed_atomic_u32_swap_if(&start))
        {
            // the worker before ended already or ends now, since it found `working` at 0 and lost the swap
            if (ctx->worker_started)
            {
                platform_worker_joined(&ctx->worker);
            }
            ctx->worker_started = platform_worker_started(&ctx->worker, arto_mount_work, ctx);
            if (ctx->worker_started == 0)
            {
                const EmbedAtomicU32StoreCfg failed = {&ctx->crystals[crystal].state, ARTO_CRYSTAL_FAILED};
                embed_atomic_u32_store(&failed);
                const EmbedAtomicU32StoreCfg idle_again = {&ctx->working, 0u};
                embed_atomic_u32_store(&idle_again);
            }
        }
    }
    const EmbedAtomicU32LoadCfg state = {&ctx->crystals[crystal].state};
    const unsigned int now = embed_atomic_u32_load(&state);
    if (ctx->crystals[crystal].changed && (now == ARTO_CRYSTAL_ASKED))
    {
        return (int)PLATFORM_MOUNT_LATER;
    }
    return now != ARTO_CRYSTAL_FAILED;
}

// `count` bytes of file `index` from `at`, from the cache once every block they cover is on the disk
static long long arto_mount_read(void *context, unsigned long long index, unsigned long long at, unsigned char *out,
                                 unsigned long long count)
{
    const ArtoMountCtx *const ctx = (const ArtoMountCtx *)context;
    const EmbedAtomicU32LoadCfg seen = {&ctx->crystals[ctx->held[index].crystal].state};
    const unsigned int state = embed_atomic_u32_load(&seen);
    if (state == ARTO_CRYSTAL_FAILED)
    {
        return -1LL;
    }
    const unsigned long long bytes = ctx->held[index].bridged;
    // the files of a crystal with writes are whole before any reader has them open
    const int streamed = !ctx->crystals[ctx->held[index].crystal].changed;
    for (unsigned long long block = at / ARTO_MOUNT_BLOCK; streamed && ((block * ARTO_MOUNT_BLOCK) < (at + count));
         block += 1ULL)
    {
        const unsigned long long block_end = (block + 1ULL) * ARTO_MOUNT_BLOCK;
        const unsigned long long size = ((block_end < bytes) ? block_end : bytes) - (block * ARTO_MOUNT_BLOCK);
        const EmbedAtomicU32LoadCfg filled = {&ctx->held[index].filled[block]};
        if (embed_atomic_u32_load(&filled) != size)
        {
            // a parent written whole has every block, and so one short of its bytes is an error
            return (state == ARTO_CRYSTAL_WRITTEN) ? -1LL : PLATFORM_MOUNT_LATER;
        }
    }
    char cached[ENTRY_PATH_CAPACITY];
    unsigned long long got = 0ULL;
    const int read = arto_cached(ctx, ctx->files[index].path, cached, EMBED_SIZEOF(cached)) &&
                     platform_file_read_at(cached, at, out, count, &got) && (got == count);
    // a read is at max the mount's 131072 bytes, which a long long holds
    return read ? (long long)count : -1LL;
}

// One change of a file of the mount: a part on the shard first, then the cached file that the readers have. Where the
// file does not take it, the part goes off the shard again
static int arto_mount_changed(ArtoMountCtx *ctx, unsigned long long index, const EntryChange *change,
                              const unsigned char *bytes)
{
    const char *const shard = ctx->crystals[ctx->held[index].crystal].path;
    const EngineSignum before = ctx->last;
    char cached[ENTRY_PATH_CAPACITY];
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if (!arto_cached(ctx, ctx->files[index].path, cached, EMBED_SIZEOF(cached)) ||
        !entry_change_pushed(shard, change, bytes, &ctx->last, &error))
    {
        arto_failed(shard, "a write did not go on top of its parts", &error);
        return 0;
    }
    if (!entry_change_placed(cached, change, bytes, &error))
    {
        arto_failed(cached, "a write did not go into the cache", &error);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        if (krep_shard_popped(shard, &error) == 0)
        {
            arto_failed(shard, "a write that failed stayed on top of its parts", &error);
        }
        ctx->last = before;
        return 0;
    }
    return 1;
}

static int arto_mount_written(void *context, unsigned long long index, unsigned long long at,
                              const unsigned char *bytes, unsigned long long count)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const EntryChange change = {ENTRY_CHANGE_WRITE, index - ctx->crystals[ctx->held[index].crystal].first, at, count};
    return arto_mount_changed(ctx, index, &change, bytes);
}

static int arto_mount_resized(void *context, unsigned long long index, unsigned long long bytes)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const EntryChange change = {ENTRY_CHANGE_RESIZE, index - ctx->crystals[ctx->held[index].crystal].first, bytes,
                                0ULL};
    return arto_mount_changed(ctx, index, &change, EMBED_NULL);
}

static int arto_mount_synced(void *context, unsigned long long index)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const char *const shard = ctx->crystals[ctx->held[index].crystal].path;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int sent = krep_shard_synced(shard, &error);
    if (sent == 0)
    {
        arto_failed(shard, "its writes did not reach the storage device", &error);
    }
    return sent;
}

// the size of a file after one change, for the tree of the mount
static int arto_mount_sized(void *context, const EntryChange *change, const unsigned char *bytes)
{
    ArtoMountCtx *const ctx = (ArtoMountCtx *)context;
    const ArtoMountCrystal *const crystal = &ctx->crystals[ctx->listing];
    (void)bytes;
    if (change->member >= crystal->files)
    {
        return 0;
    }
    unsigned long long *const size = &ctx->files[crystal->first + change->member].bytes;
    const unsigned long long end = change->at + change->count;
    *size = ((change->kind == ENTRY_CHANGE_RESIZE) || (end > *size)) ? end : *size;
    return 1;
}

// The writes on top of each shard of the mount. They give the sizes of its files. The shard that takes writes gives its
// last signum too. Each write passes the check of its signum here. 0 with the failure said
static int arto_mount_changes(ArtoMountCtx *ctx, int writes)
{
    for (unsigned long long crystal = 0ULL; crystal < ctx->crystal_count; crystal += 1ULL)
    {
        const char *const path = ctx->crystals[crystal].path;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        EntryParts parts;
        if (!entry_is_shard(path))
        {
            continue;
        }
        ctx->listing = crystal;
        int ok = entry_parts_read(path, &parts, &error);
        if (ok)
        {
            ctx->crystals[crystal].changed = (writes != 0) || (parts.count > (parts.set + 1ULL));
            ok = entry_changes_walked(path, &parts, arto_mount_sized, ctx, &ctx->last, &error);
            entry_parts_given(&parts);
        }
        if (ok == 0)
        {
            arto_failed(path, "the writes on top of its crystals did not verify", &error);
            return 0;
        }
    }
    return 1;
}

// The files of every crystal, read from their heads and construction sets: once to count them and once to place
// them. 0 with the failure said
static int arto_mount_tree(ArtoMountCtx *ctx)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long counted = 0ULL;
    for (int pass = 0; pass < 2; pass += 1)
    {
        ctx->counting = (pass == 0);
        ctx->file_count = 0ULL;
        for (unsigned long long crystal = 0ULL; crystal < ctx->crystal_count; crystal += 1ULL)
        {
            ctx->listing = crystal;
            ctx->crystals[crystal].first = ctx->file_count;
            if (entry_parent_listed(ctx->crystals[crystal].path, arto_mount_listed, ctx, &error) == 0)
            {
                arto_failed(ctx->crystals[crystal].path, "its files did not list from its construction set", &error);
                return 0;
            }
            ctx->crystals[crystal].files = ctx->file_count - ctx->crystals[crystal].first;
        }
        if (pass == 0)
        {
            counted = ctx->file_count;
            // the mount serves the tree until it ends, and no call holds that life: the persistent tier
            ctx->files =
                (PlatformMountFile *)platform_cell_cleared((embed_word)counted + 1u, EMBED_SIZEOF(PlatformMountFile),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            ctx->held =
                (ArtoMountFile *)platform_cell_cleared((embed_word)counted + 1u, EMBED_SIZEOF(ArtoMountFile),
                                                       platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            ctx->names = (char *)platform_cell_taken((embed_word)ctx->names_capacity + 1u,
                                                     platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
            if ((ctx->files == EMBED_NULL) || (ctx->held == EMBED_NULL) || (ctx->names == EMBED_NULL))
            {
                arto_text(1, "arto: the mount's tree takes more memory than -M gives\n");
                return 0;
            }
        }
    }
    return ctx->file_count == counted;
}

// The cells of the mount back to the pool, and the files that it wrote into the cache removed
static void arto_mount_released(ArtoMountCtx *ctx)
{
    for (unsigned long long file = 0ULL; (ctx->held != EMBED_NULL) && (file < ctx->file_count); file += 1ULL)
    {
        char cached[ENTRY_PATH_CAPACITY];
        if (arto_cached(ctx, ctx->files[file].path, cached, EMBED_SIZEOF(cached)))
        {
            (void)platform_file_removed(cached);
        }
        platform_cell_released(ctx->held[file].filled, platform_place_g_program_owner);
    }
    platform_cell_released(ctx->held, platform_place_g_program_owner);
    platform_cell_released(ctx->files, platform_place_g_program_owner);
    platform_cell_released(ctx->names, platform_place_g_program_owner);
    platform_cell_released(ctx->asked, platform_place_g_program_owner);
    platform_cell_released(ctx->crystals, platform_place_g_program_owner);
}

static int arto_mount(const ArtoArgs *args)
{
    ArtoMountCtx *const ctx = &s_mount;
    char cache[ENTRY_PATH_CAPACITY];
    // the cache sits beside the mount where -o names none, since a cache under the mount would hide behind it
    const int named = (args->out != EMBED_NULL) ? arto_suffixed(cache, EMBED_SIZEOF(cache), args->out, "")
                                                : arto_suffixed(cache, EMBED_SIZEOF(cache), args->folder, ".cache");
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    if ((named == 0) || (platform_folders_made(cache, 0700u) == 0))
    {
        arto_failed(cache, "the cache folder was not made", &error);
        return 0;
    }
    ctx->cache = cache;
    ctx->lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    ctx->crystal_count = (unsigned long long)(args->argc - args->first_path);
    // the mount serves the crystals until it ends, and no call holds that life: the persistent tier
    ctx->crystals =
        (ArtoMountCrystal *)platform_cell_cleared((embed_word)ctx->crystal_count, EMBED_SIZEOF(ArtoMountCrystal),
                                                  platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ctx->asked =
        (unsigned long long *)platform_cell_cleared((embed_word)ctx->crystal_count, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int held = 0;
    int ok = (ctx->crystals != EMBED_NULL) && (ctx->asked != EMBED_NULL);
    for (unsigned long long crystal = 0ULL; ok && (crystal < ctx->crystal_count); crystal += 1ULL)
    {
        ctx->crystals[crystal].path = args->argv[args->first_path + (int)crystal];
    }
    // A mount that takes writes holds its shard from here to its end. The open takes a stopped write off first
    if (ok && args->writes)
    {
        unsigned long long parts = 0ULL;
        if ((ctx->crystal_count != 1ULL) || (entry_is_shard(ctx->crystals[0].path) == 0))
        {
            arto_text(1, "arto: -W takes one shard (.ksh)\n");
            ok = 0;
        }
        else if ((args->sealed != 0) || arto_sealed(ctx->crystals[0].path))
        {
            arto_failed(ctx->crystals[0].path, "it has a seal (.ksg) beside it, which a write would break", &error);
            ok = 0;
        }
        else if (krep_shard_resumed(ctx->crystals[0].path, EMBED_NULL, EMBED_NULL, 0ULL, &parts, &error) == 0)
        {
            arto_failed(ctx->crystals[0].path,
                        "it did not open for writes: it is damaged, or another program writes to it", &error);
            ok = 0;
        }
        held = ok;
    }
    ok = ok && arto_mount_tree(ctx) && arto_mount_changes(ctx, args->writes);
    char said[ARTO_LINE_BYTES];
    VerbaLinea err_msg = mmgr_line_over(said, EMBED_SIZEOF(said));
    if (ok)
    {
        ctx->mount.files = ctx->files;
        ctx->mount.file_count = ctx->file_count;
        ctx->mount.context = ctx;
        ctx->mount.opened = arto_mount_opened;
        ctx->mount.read = arto_mount_read;
        if (args->writes)
        {
            ctx->mount.written = arto_mount_written;
            ctx->mount.resized = arto_mount_resized;
            ctx->mount.synced = arto_mount_synced;
        }
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, args->folder);
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, ctx->file_count, 1u);
        mmgr_line_put(&line, " files of ");
        mmgr_line_decimal(&line, ctx->crystal_count, 1u);
        mmgr_line_put(&line, args->writes ? " crystals served, with writes, until fusermount3 -u unmounts it\n"
                                          : " crystals served, read only, until fusermount3 -u unmounts it\n");
        arto_say(0, &line);
        ok = platform_mount_served(&ctx->mount, args->folder, &err_msg);
    }
    // A worker that decodes a crystal whole runs to its end before it stops. A shard stops at its next piece
    const EmbedAtomicU32StoreCfg stop = {&ctx->stopping, 1u};
    embed_atomic_u32_store(&stop);
    if (ctx->worker_started)
    {
        platform_worker_joined(&ctx->worker);
    }
    // every write that a reader made goes to the storage device, after a mount that failed too
    if (held && (krep_shard_ended(ctx->crystals[0].path, 1, &error) == 0))
    {
        arto_failed(ctx->crystals[0].path, "its last writes did not reach the storage device", &error);
        ok = 0;
    }
    arto_mount_released(ctx);
    if ((ok == 0) && (mmgr_line_finish(&err_msg) != 0u))
    {
        arto_failed(args->folder, said, &error);
    }
    return ok;
}

// The milliseconds of each phase of the run on the error stream, one line each. Then the time that no phase holds,
// and the whole run, `total` nanoseconds
static void arto_phases_said(unsigned long long total)
{
    char text[ARTO_LINE_BYTES];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    unsigned long long phased = 0ULL;
    for (unsigned int phase = 0u; phase < (unsigned int)ENTRY_PHASE_COUNT; phase += 1u)
    {
        const unsigned long long nanoseconds = entry_phase_nanoseconds((EntryPhase)phase);
        phased += nanoseconds;
        mmgr_line_put(&line, "arto: phase ");
        mmgr_line_put(&line, entry_phase_name((EntryPhase)phase));
        mmgr_line_put(&line, " ");
        mmgr_line_decimal(&line, nanoseconds / 1000000ULL, 1u);
        mmgr_line_put(&line, " ms\n");
    }
    mmgr_line_put(&line, "arto: phase other ");
    mmgr_line_decimal(&line, ((total > phased) ? (total - phased) : 0ULL) / 1000000ULL, 1u);
    mmgr_line_put(&line, " ms\narto: phase total ");
    mmgr_line_decimal(&line, total / 1000000ULL, 1u);
    mmgr_line_put(&line, " ms\n");
    arto_say(1, &line);
}

// The interrupt of the terminal. It asks the run to stop, and the run then ends through the close of the platform. The
// device thus stops before the pages of the pool go back
static void arto_interrupted(int number)
{
    (void)number;
    entry_stop_ask();
}

// The counts of a run of paths, which the line at its end gives
typedef struct
{
    const ArtoArgs *args;
    unsigned long long paths;
    unsigned long long failed;
} ArtoRun;

// The path of a crystal or a shard that is not there, for each mode that reads one. Its failure line names that
// cause, and the table of -t gives it a line. 1 where the path is not there
static int arto_crystal_missing(const ArtoArgs *args, const char *path)
{
    if ((args->mode == ARTO_COMPRESS) || entry_exists(path))
    {
        return 0;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    arto_failed(path, "no such crystal or shard", &error);
    if (args->mode == ARTO_TEST)
    {
        (void)arto_test_failed(path);
    }
    return 1;
}

// One path of the run, through the call of its mode. Under -v the time of the path follows on the error stream
static void arto_path_run(ArtoRun *run, const char *path)
{
    const ArtoArgs *const args = run->args;
    if (entry_stop_asked() != 0)
    {
        return;
    }
    const unsigned long long begun = platform_clock_ns();
    const unsigned long long lanes_most = args->memory / ENTRY_TILE_LANE_BYTES;
    const int ok = arto_crystal_missing(args, path)  ? 0
                   : (args->mode == ARTO_COMPRESS)   ? arto_compress(args, path)
                   : (args->mode == ARTO_DECOMPRESS) ? arto_decompress(args, path)
                   : (args->mode == ARTO_PACK)       ? arto_pack(args, path)
                   : (args->mode == ARTO_TEST)       ? arto_test(path, lanes_most)
                                                     : arto_list(path);
    run->paths += 1ULL;
    run->failed += (ok == 0) ? 1ULL : 0ULL;
    if (args->verbose != 0)
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "arto: ");
        mmgr_line_put(&line, path);
        mmgr_line_put(&line, ": ");
        mmgr_line_decimal(&line, (platform_clock_ns() - begun) / 1000000ULL, 1u);
        mmgr_line_put(&line, " ms\n");
        arto_say(1, &line);
    }
}

// A path that the walk of -r hears. A compress takes each file that arto reads, and each store as one source with no
// walk into it. It takes no file of a crystal. The other modes take each crystal and each shard
static int arto_run_heard(ArtoWalk *walk, unsigned int event)
{
    ArtoRun *const run = (ArtoRun *)walk->context;
    const int compress = run->args->mode == ARTO_COMPRESS;
    if (event == ARTO_WALK_LEFT)
    {
        return 1;
    }
    if (event == ARTO_WALK_FOLDER)
    {
        const int store = compress && (entry_parent_format(walk->path) != 0u);
        if (store)
        {
            arto_path_run(run, walk->path);
        }
        return (store == 0) && (entry_stop_asked() == 0);
    }
    const int taken = compress
                          ? ((arto_crystal_file(walk->path) == 0) && (entry_parent_format(walk->path) != 0u))
                          : (arto_ends(walk->path, ENTRY_CRYSTAL_SUFFIX) || arto_ends(walk->path, ENTRY_SHARD_SUFFIX));
    if (taken)
    {
        arto_path_run(run, walk->path);
    }
    return 1;
}

// Each path of the words through its mode. Under -r a folder that is no store of a compress is a walk. A run of many
// paths, or one under -v, ends with the line of its counts on the error stream. 1 where every path passed
static int arto_paths_run(const ArtoArgs *args)
{
    ArtoRun run = {args, 0ULL, 0ULL};
    int walks_failed = 0;
    if (args->tsv != 0)
    {
        arto_text(0, (args->mode == ARTO_TEST) ? "path\tresult\troot\n"
                                               : "path\tpart\tkind\tt\tz\ty\tx\tbytes\traw_bytes\troot\n");
    }
    for (int at = args->first_path; (at < args->argc) && (entry_stop_asked() == 0); at += 1)
    {
        const char *const path = args->argv[at];
        const int walked = (args->recursive != 0) && platform_folder_is(path) &&
                           ((args->mode != ARTO_COMPRESS) || (entry_parent_format(path) == 0u));
        if (walked == 0)
        {
            arto_path_run(&run, path);
            continue;
        }
        // the walk holds a path's bytes, and so it takes a cell of the temporary tier for the walk of one folder
        ArtoWalk *const walk = (ArtoWalk *)platform_cell_cleared(
            1u, EMBED_SIZEOF(ArtoWalk), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if ((walk == EMBED_NULL) || (arto_walked(walk, path, arto_run_heard, &run) == 0))
        {
            EngineError none;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &none, .bytes = EMBED_SIZEOF(none), .val = 0);
            arto_failed(path, "a folder under it did not list, or a path did not fit", &none);
            walks_failed = 1;
        }
        platform_cell_released(walk, platform_place_g_program_owner);
    }
    if ((run.paths > 1ULL) || (args->recursive != 0) || (args->verbose != 0))
    {
        char text[ARTO_LINE_BYTES];
        VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&line, "arto: ");
        mmgr_line_decimal(&line, run.paths, 1u);
        mmgr_line_put(&line, (run.paths == 1ULL) ? " path, " : " paths, ");
        mmgr_line_decimal(&line, run.paths - run.failed, 1u);
        mmgr_line_put(&line, " passed, ");
        mmgr_line_decimal(&line, run.failed, 1u);
        mmgr_line_put(&line, " failed\n");
        arto_say(1, &line);
    }
    return (run.failed == 0ULL) && (walks_failed == 0);
}

int program_main(int argc, char **argv)
{
    ArtoArgs args;
    if (arto_parsed(argc, argv, &args) == 0)
    {
        arto_usage(1);
        return 2;
    }
    if (args.mode == ARTO_HELP)
    {
        arto_usage(0);
        return 0;
    }
    if (args.mode == ARTO_VERSION)
    {
        arto_text(0, "arto " ARTO_REVISION "\n");
        return 0;
    }
    s_arto_quiet = args.quiet;
    s_arto_tsv = args.tsv;
    // The limit of the threads comes before the first thread starts. The runs of items read the processors of the
    // environment first, and so it takes the limit too
    if (args.threads != 0u)
    {
        platform_processors_limited(args.threads);
        char count[24];
        VerbaLinea line = mmgr_line_over(count, EMBED_SIZEOF(count));
        mmgr_line_decimal(&line, args.threads, 1u);
        (void)mmgr_line_finish(&line);
        (void)platform_environment_set("TESSERA_RUN_PROCESSORS", count);
    }
    const unsigned long long begun = platform_clock_ns();
    // a mount serves until its system unmounts it, and its interrupt stays with the system
    if (args.mode != ARTO_MOUNT)
    {
        (void)platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, arto_interrupted);
    }
    // The budget of the run, and the pool of the device at it where the program reaches one. With no -M and no
    // device, the budget is the host's pool. A source past it thus goes into tiles
    args.memory = entry_memory_budget(args.memory);
    args.memory = (args.memory != 0ULL) ? args.memory : s_pool_bytes;
    int failed = 0;
    krep_disk_sealing(args.sealed);
    if (args.mode == ARTO_MOUNT)
    {
        failed = arto_mount(&args) ? 0 : 1;
    }
    else if (args.mode == ARTO_SIEVE)
    {
        failed = arto_sieve(argv[args.first_path], args.member, args.axes, args.channel, args.prefer.goal,
                            args.memory / ENTRY_TILE_LANE_BYTES)
                     ? 0
                     : 1;
    }
    else
    {
        failed = arto_paths_run(&args) ? 0 : 1;
    }
    if (args.phases != 0)
    {
        arto_phases_said(platform_clock_ns() - begun);
    }
    if (entry_stop_asked() != 0)
    {
        platform_terminal_write(1, "arto: stopped by an interrupt\n", 30u);
    }
    // A run that refuses its source early can come here while the worker still starts the device. The worker pins
    // pages of the pool, and the close frees them. This call waits for the worker, and so the close comes after it
    (void)entry_on_device();
    return failed;
}
