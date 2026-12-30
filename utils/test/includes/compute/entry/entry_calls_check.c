// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_calls_check.c: the calls of entry.h, entry_crystal.h and period.h that arto does not make and the engine does.
// Some of them list a folder, read the graph of a GEFF store, or read a span ahead. The others write a report, latch an
// error, make a folder, or draw a period. Each call also gets the arguments that it must refuse.
//
//     entry_calls_check <folder of entry_sweep_files.py> <folder to write>
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/entry/entry_crystal.h"
#include "compute/period/period.h"
#include "file_defs/krep/krep_sections.h"
#include "formats/zarr/zarr.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define CHECK_PATH 1024u
// a path of check_under stays whole until this many more of them
#define CHECK_PATHS 64u
#define CHECK_VOXELS 720u

static unsigned int s_passed;
static unsigned int s_failed;
static char s_text[65536];

static void check(int passed, const char *what)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    if (!passed)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "  FAIL  ");
        mmgr_line_put(out, what);
        mmgr_line_ch(out, '\n');
        platform_line_out_ended();
    }
}

static EngineError check_error(void)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    return error;
}

static int check_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = other,
                      .ci = EMBED_FALSE) != 0;
}

static const char *check_under(const char *folder, const char *leaf)
{
    static char paths[CHECK_PATHS][CHECK_PATH];
    static unsigned int turn;
    turn = (turn + 1u) % CHECK_PATHS;
    (void)entry_joined(paths[turn], CHECK_PATH, folder, leaf);
    return paths[turn];
}

// a line over the check's text, and the text that it then holds
static VerbaLinea check_line(void)
{
    s_text[0] = '\0';
    return mmgr_line_over(s_text, sizeof(s_text));
}

static int check_line_has(VerbaLinea *line, const char *wanted)
{
    (void)mmgr_line_finish(line);
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = wanted) != 0;
}

static void check_latch(void)
{
    EngineError first = check_error();
    EngineError second = check_error();
    EngineError read = check_error();
    engine_error_clear();
    engine_error_latch(&first);
    engine_error_read(&read);
    check(read.type == ENGINE_ERROR_NONE, "an error of no type does not latch");
    first.type = ENGINE_ERROR_REQUEST;
    second.type = ENGINE_ERROR_LOGIC;
    engine_error_latch(&first);
    engine_error_latch(&second);
    engine_error_read(&read);
    check(read.type == ENGINE_ERROR_REQUEST, "the first error stays latched");
    engine_error_clear();
    engine_error_read(&read);
    check(read.type == ENGINE_ERROR_NONE, "a clear leaves no error");
}

static void check_folders(const char *folder)
{
    char path[CHECK_PATH];
    const char *const deep = check_under(folder, "one/two//three/file");
    check(engine_directories_make(deep, 0) && platform_folder_is(check_under(folder, "one/two/three")) &&
              !platform_folder_is(deep),
          "the folders above a path are made, and the path is not");
    check(engine_directories_make(deep, 1) && platform_folder_is(deep), "the last folder is made where the call asks");
    check(engine_directories_make(deep, 1), "folders that are there are no failure");
    unsigned int made = 0u;
    const char *const other = check_under(folder, "four/five");
    check(entry_directories_make(other, 1, &made) && (made == 2u), "the call counts the folders that it makes");
    entry_directories_remove(other, 1, 0u);
    check(platform_folder_is(other), "a count of 0 removes no folder");
    entry_directories_remove(other, 1, made);
    check(!platform_folder_is(check_under(folder, "four")), "the call removes the folders that it made");
    check(platform_file_written(check_under(folder, "file"), "x", 1ULL) &&
              !engine_directories_make(check_under(folder, "file/under/it"), 0),
          "no folder goes under a file");
    check(entry_exists(folder) && !entry_is_file(folder) && entry_is_file(check_under(folder, "file")) &&
              !entry_is_file(check_under(folder, "absent")),
          "a folder is no file, and an absent path is neither");
    check(engine_program_directory(path, sizeof(path)) && platform_folder_is(path), "the program has its folder");
    check(!engine_program_directory(path, 4u) && (path[0] == '\0'), "a room of 4 bytes holds no folder");
    check(!engine_program_directory(path, 1u) && !engine_program_directory(0, sizeof(path)),
          "the folder of the program needs a room");
    check(engine_sample_path(path, sizeof(path), "set", "cell", ".kcr") && check_same(path, "set/cell/cell.kcr"),
          "a sample's crystal has the path set/sample/sample.kcr");
    check(!engine_sample_path(path, 9u, "set", "cell", ".kcr"), "a path past its room is refused");
    check(!entry_joined(path, 4u, "set", "cell") && !entry_joined(path, 0u, "set", "cell"),
          "a joined path past its room is refused");
}

static int check_worked(void *context, unsigned long long item)
{
    unsigned long long *const seen = (unsigned long long *)context;
    seen[item] += 1ULL;
    return 1;
}

static void check_tools(const char *files)
{
    const EngineIngestTools *const tools = entry_ingest_tools();
    unsigned char from[4] = {1u, 2u, 3u, 4u};
    unsigned char into[4] = {0u};
    EngineBytesRequest raw;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &raw, .bytes = sizeof(raw), .val = 0);
    raw.in = from;
    raw.in_bytes = 4ULL;
    raw.out = into;
    raw.out_capacity = 4ULL;
    check((tools->decode[ENGINE_CODEC_RAW](&raw) == 4LL) && (into[3] == 4u), "a raw decode copies its bytes");
    raw.out_capacity = 3ULL;
    check((tools->decode[ENGINE_CODEC_RAW](&raw) < 0LL) && (tools->decode[ENGINE_CODEC_RAW](0) < 0LL),
          "a raw decode past its room is refused");
    // The count of the workers comes from the system or from a number of the run. A text that is no number leaves it to
    // the system
    static const char *const NAMED[5] = {"", "2", "2x", "x", "0"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        unsigned long long seen[8] = {0ULL};
        (void)platform_environment_set("TESSERA_RUN_PROCESSORS", NAMED[at]);
        check(tools->each(8ULL, check_worked, seen) && (seen[0] == 1ULL) && (seen[7] == 1ULL), "each item runs once");
    }
    check(entry_phase_nanoseconds(ENTRY_PHASE_COUNT) == 0ULL, "a phase past the last has no time");
    entry_phase_timed(ENTRY_PHASE_COUNT, 0ULL);
    entry_phase_timed(ENTRY_PHASE_READ, 0ULL);
    check((entry_phase_nanoseconds(ENTRY_PHASE_READ) != 0ULL) &&
              check_same(entry_phase_name(ENTRY_PHASE_READ), "read") &&
              check_same(entry_phase_name(ENTRY_PHASE_COUNT), ""),
          "a phase has its time and its name");

    // Two samples read ahead, and a third takes the place of the oldest
    const char *const archive = check_under(files, "spans.zip");
    unsigned long long bytes = 0ULL;
    (void)platform_file_size(archive, &bytes);
    unsigned char *const plain =
        (unsigned char *)platform_cell_taken(bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const spanned =
        (unsigned char *)platform_cell_taken(bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((plain == 0) || (spanned == 0))
    {
        check(0, "the bytes of the archive have a room");
        return;
    }
    EngineError error = check_error();
    const EngineFileRange whole = {archive, 0ULL, bytes, plain};
    check(tools->read(&whole) == (long long)bytes, "a range outside each span comes from the file");
    check((engine_source_prefetch(archive, "one", 0) != 0L) && (engine_source_prefetch(0, "one", &error) != 0L) &&
              (engine_source_prefetch(archive, 0, &error) != 0L) &&
              (engine_source_prefetch(files, "one", &error) != 0L) &&
              (engine_source_prefetch(archive, "absent", &error) != 0L) &&
              (engine_source_prefetch(check_under(files, "text.bin"), "one", &error) != 0L),
          "a span needs an archive, a sample that it has, and an error");
    error = check_error();
    check((engine_source_prefetch(archive, "one", &error) == 0L) &&
              (engine_source_prefetch(archive, "two", &error) == 0L),
          "two samples read ahead");
    // each place of the archive reads as the file has it, inside a span, across its ends and outside it
    int equal = 1;
    for (unsigned long long at = 0ULL; at < bytes; at += (bytes / 97ULL) + 1ULL)
    {
        const unsigned long long count = ((bytes - at) < 64ULL) ? (bytes - at) : 64ULL;
        const EngineFileRange range = {archive, at, count, spanned};
        equal = equal && (tools->read(&range) == (long long)count) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = spanned, .other = plain + at, .bytes = count) == 0);
    }
    check(equal, "a range inside a span equals the file");
    const EngineFileRange other = {check_under(files, "npy_u2.npy"), 0ULL, 6ULL, spanned};
    check((tools->read(&other) == 6LL) && (spanned[1] == 'N'), "a range of another file comes from that file");
    check((engine_source_prefetch(archive, "three", &error) == 0L) &&
              (engine_source_prefetch(archive, "one", &error) == 0L),
          "a later sample takes the place of the oldest span");
    // an archive that a span no longer fits on the disk: the file goes short under the span
    const char *const cut = check_under(files, "spans_cut.zip");
    check(platform_file_written(cut, plain, bytes) && (engine_source_prefetch(cut, "one", &error) == 0L),
          "a copy reads ahead");
    entry_spans_released();
    platform_cell_released(spanned, platform_place_g_program_owner);
    platform_cell_released(plain, platform_place_g_program_owner);
}

static void check_names_given(char **names, unsigned int count)
{
    for (unsigned int at = 0u; (names != 0) && (at < count); at += 1u)
    {
        platform_cell_released(names[at], platform_place_g_program_owner);
    }
    platform_cell_released(names, platform_place_g_program_owner);
}

static void check_listings(const char *files, const char *folder)
{
    char **names = 0;
    const char *const sources = check_under(folder, "sources");
    (void)engine_directories_make(sources, 1);
    static const char *const FILED[7] = {"b.tif",       "a.OME.TIFF", "ab.npy",  "c.txt",
                                         ".hidden.tif", "a.b.zarr",   "a.nii.gz"};
    int written = 1;
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        written = written && platform_file_written(check_under(sources, FILED[at]), "x", 1ULL);
    }
    unsigned int count = engine_source_samples(sources, &names);
    check(written && (count == 5u) && (names != 0) && check_same(names[0], "a") && check_same(names[1], "a") &&
              check_same(names[2], "a.b") && check_same(names[3], "ab") && check_same(names[4], "b"),
          "a folder lists its sources by their stems, in the order of their bytes");
    check_names_given(names, count);
    count = engine_source_samples(check_under(folder, "absent"), &names);
    check(count == 0u, "a folder that is not there lists no source");
    check_names_given(names, count);
    count = engine_source_samples(check_under(files, "table.parquet"), &names);
    check(count != 0u, "a parquet file lists its members");
    check_names_given(names, count);
    count = engine_source_samples(check_under(files, "text.bin"), &names);
    check(count == 0u, "a file of no format lists no source");
    check_names_given(names, count);

    // a set of two samples, one of them with a crystal
    const char *const set = check_under(folder, "set");
    unsigned long long bytes = 0ULL;
    const char *const crystal = check_under(folder, "made.kcr");
    check(platform_file_size(crystal, &bytes) && engine_directories_make(check_under(set, "cell"), 1) &&
              engine_directories_make(check_under(set, "empty"), 1),
          "the set has its folders");
    unsigned char *const cell =
        (unsigned char *)platform_cell_taken(bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const EngineFileRange range = {crystal, 0ULL, bytes, cell};
    check((cell != 0) && (entry_ingest_tools()->read(&range) == (long long)bytes) &&
              platform_file_written(check_under(set, "cell/cell.kcr"), cell, bytes),
          "the set has its crystal");
    platform_cell_released(cell, platform_place_g_program_owner);
    count = engine_set_samples(set, &names);
    check((count == 1u) && check_same(names[0], "cell"), "a set lists the samples that have a crystal");
    check_names_given(names, count);
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    EngineError error = check_error();
    check((engine_iapx_head(set, "cell", extent, &error) == 0L) && (extent[1] == 3ULL) && (extent[2] == 12ULL) &&
              (extent[3] == 14ULL),
          "the head of a sample gives its extent");
    check((engine_iapx_head(set, "empty", extent, &error) != 0L) && (engine_iapx_head(set, "cell", extent, 0) != 0L),
          "a sample with no crystal has no head");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = 5000u, .val = 'a');
    s_text[5000] = '\0';
    error = check_error();
    check(engine_iapx_head(set, s_text, extent, &error) != 0L, "a path past the capacity has no head");

    char found[CHECK_PATH];
    check(engine_source_find(files, "npy_u2", found, sizeof(found)) &&
              !engine_source_find(files, "absent", found, sizeof(found)) &&
              !engine_source_find(files, "npy_u2", found, 5u),
          "a sample's source is found by its suffix");
    unsigned long long lanes = 0ULL;
    error = check_error();
    check((engine_source_lanes(files, "npy_u2", &lanes, &error) == 0L) && (lanes == (3ULL * 12ULL * 14ULL)),
          "a source gives its lanes with no read");
    check((engine_source_lanes(check_under(files, "zipped.npz"), "a", &lanes, &error) == 0L) && (lanes == 288ULL),
          "a member of an archive gives its lanes");
    check((engine_source_lanes(files, "absent", &lanes, &error) != 0L) &&
              (engine_source_lanes(0, "a", &lanes, &error) != 0L) &&
              (engine_source_lanes(files, 0, &lanes, &error) != 0L) &&
              (engine_source_lanes(files, "a", 0, &error) != 0L) &&
              (engine_source_lanes(files, "a", &lanes, 0) != 0L) &&
              (engine_source_lanes(files, "npy_none", &lanes, &error) != 0L),
          "a source that is not there, or that holds nothing, gives no lanes");
}

static void check_graphs(const char *files)
{
    EngineGeff graph;
    check((engine_geff_read(check_under(files, "graph.geff"), &graph) == 0L) && (graph.nodes == 3ULL) &&
              (graph.edges == 2ULL) && (graph.node_identity[2] == 12ULL) &&
              (graph.node_place[(4ULL * 1ULL) + 2ULL] == 21LL) && (graph.edge_ends[3] == 12ULL),
          "a graph gives its nodes, their places and its edges");
    engine_geff_release(&graph);
    check((graph.nodes == 0ULL) && (graph.edge_ends == 0), "a graph given back holds nothing");
    check((engine_geff_read(check_under(files, "graph_no_edges.geff"), &graph) == 0L) && (graph.edges == 0ULL),
          "a graph can have no edge");
    engine_geff_release(&graph);
    static const char *const BROKEN[7] = {"graph_absent.geff",    "graph_no_place.geff", "graph_rows.geff",
                                          "graph_float.geff",     "graph_narrow.geff",   "graph_rank.geff",
                                          "graph_edges_rank.geff"};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        check(engine_geff_read(check_under(files, BROKEN[at]), &graph) != 0L, BROKEN[at]);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_text, .bytes = 5000u, .val = 'a');
    s_text[5000] = '\0';
    check(engine_geff_read(s_text, &graph) != 0L, "a graph past the capacity of a path is refused");
}

static void check_reports(void)
{
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    VerbaLinea line = check_line();
    entry_seal_failure(&line, &record);
    check(check_line_has(&line, "did not read as a crystal"), "a file that did not read says so");
    record.crystal_read = 1ULL;
    record.extent_differ = 1ULL;
    line = check_line();
    entry_seal_failure(&line, &record);
    check(check_line_has(&line, "extent disagrees"), "an extent that differs says so");
    record.extent_differ = 0ULL;
    record.roots_differ = 2ULL;
    line = check_line();
    entry_seal_failure(&line, &record);
    check(check_line_has(&line, "stopped before a root was rebuilt"), "a check that stopped says so");
    record.root_rebuilt = 1ULL;
    line = check_line();
    entry_seal_failure(&line, &record);
    check(check_line_has(&line, "rebuilt against the file's"), "a root that differs says so");

    EngineSetReport report;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &report, .bytes = sizeof(report), .val = 0);
    report.sealed = 2ULL;
    line = check_line();
    entry_report_total(&line, &report, 2u);
    check(check_line_has(&line, "the set's root, sealing"), "a set whose samples all verified has a root");
    report.crystal_bytes = 1ULL;
    report.raw_bytes = 3ULL;
    line = check_line();
    entry_report_total(&line, &report, 3u);
    check(check_line_has(&line, "33.3%"), "the share of the bytes has one decimal");
    line = check_line();
    entry_report_total(&line, &report, 3u);
    check(check_line_has(&line, "no set root"), "a set with a sample that did not verify has no root");
    char one[] = "one";
    char other[] = "other";
    char *samples[2] = {one, other};
    check(entry_report_capacity(samples, 2ULL, "source", "set") > entry_report_capacity(samples, 1ULL, "source", "set"),
          "each sample adds to the room of a report");
}

static void check_bits(void)
{
    static int values[4u * 8u * 8u];
    for (unsigned int at = 0u; at < (4u * 64u); at += 1u)
    {
        values[at] = (int)(at % 7u) - 3;
    }
    const unsigned long long extent[4] = {1ULL, 4ULL, 8ULL, 8ULL};
    const unsigned long long none[4] = {1ULL, 0ULL, 8ULL, 8ULL};
    const unsigned long long far[4] = {1ULL << 41u, 1ULL, 1ULL, 1ULL};
    const unsigned long long many[4] = {1ULL << 30u, 1ULL << 30u, 1ULL, 1ULL};
    unsigned long long bits = 0ULL;
    EngineError error = check_error();
    check((engine_lattice_bits(values, extent, &bits, &error) == 0L) && (bits != 0ULL),
          "a lattice has a count of bits");
    check((engine_lattice_bits(0, extent, &bits, &error) != 0L) &&
              (engine_lattice_bits(values, extent, 0, &error) != 0L) &&
              (engine_lattice_bits(values, 0, &bits, &error) != 0L) &&
              (engine_lattice_bits(values, none, &bits, &error) != 0L) &&
              (engine_lattice_bits(values, extent, &bits, 0) != 0L),
          "a lattice needs its values, its extent, its count and an error");
    check((entry_lanes(far) == 0ULL) && (entry_lanes(many) == 0ULL), "an extent past the bound has no lanes");
    values[0] = 2147483647;
    values[1] = -2147483647;
    error = check_error();
    check(engine_lattice_bits(values, extent, &bits, &error) != 0L,
          "a value past the limit of a coefficient is refused");
}

// the elements of a parent through the lanes and back, in the axes and the element given
static void check_elements(const char *axes, unsigned int rank, unsigned int bytes, unsigned int type, const char *what)
{
    static unsigned char elements[4096];
    static unsigned char back[4096];
    static unsigned short lanes[2048];
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = sizeof(stream), .val = 0);
    const unsigned int planes = entry_parent_planes(KREP_PARENT_ELEMENT(bytes, type));
    const unsigned long long sizes[4] = {2ULL, 3ULL, 4ULL, 5ULL};
    unsigned long long count = 1ULL;
    stream.parent.element = KREP_PARENT_ELEMENT(bytes, type);
    stream.parent.channels = 1ULL;
    for (unsigned int target = 0u; target < 4u; target += 1u)
    {
        stream.extent[target] = 1ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            stream.extent[target] = (axes[axis] == "tzyx"[target]) ? sizes[target] : stream.extent[target];
        }
        count *= stream.extent[target];
    }
    stream.extent[0] *= planes;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        stream.parent.axes |= (unsigned long long)(unsigned char)axes[axis] << (8u * axis);
    }
    stream.lane_offset = (type == ENGINE_ELEMENT_SIGNED) ? 0x8000ULL : 0ULL;
    for (unsigned long long at = 0ULL; at < (count * bytes); at += 1ULL)
    {
        elements[at] = (unsigned char)((at * 37ULL) + 11ULL);
        back[at] = 0u;
    }
    EngineError error = check_error();
    check(entry_parent_lanes(elements, count * bytes, &stream, lanes, &error) &&
              entry_parent_elements(lanes, &stream, back, count * bytes, &error) &&
              (EMBED_CALL(memor.cmp, MemoriaCfg, .src = elements, .other = back, .bytes = count * bytes) == 0),
          what);
    check(!entry_parent_lanes(elements, (count * bytes) - 1ULL, &stream, lanes, &error) &&
              !entry_parent_elements(lanes, &stream, back, (count * bytes) - 1ULL, &error),
          "elements past their room are refused");
    if ((bytes == 1u) && (type == ENGINE_ELEMENT_UNSIGNED))
    {
        lanes[0] = 256u;
        check(!entry_parent_elements(lanes, &stream, back, count, &error), "a lane past a byte is refused");
    }
    stream.lane_offset ^= 0x8000ULL;
    check(!entry_parent_lanes(elements, count * bytes, &stream, lanes, &error),
          "a lane offset of another type is refused");
    stream.lane_offset ^= 0x8000ULL;
    stream.parent.axes |= stream.parent.axes << (8u * rank);
    check(!entry_parent_lanes(elements, count * bytes, &stream, lanes, &error), "an axis named twice is refused");
    stream.parent.axes = (unsigned long long)'q';
    check(!entry_parent_lanes(elements, count * bytes, &stream, lanes, &error), "an axis of no letter is refused");
    stream.parent.axes = 0ULL;
    check(!entry_parent_lanes(elements, count * bytes, &stream, lanes, &error), "a parent with no axis is refused");
}

static void check_sources(const char *files, const char *folder)
{
    unsigned long long extent[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned short *volume = 0;
    EngineError error = check_error();
    EngineSourceRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
    check((engine_source_read(0, extent, &volume) != 0L) && (engine_source_read(&request, extent, &volume) != 0L),
          "a read needs a request and an error");
    request.path = check_under(files, "npy_i2.npy");
    request.axes = "zyx";
    request.error = &error;
    check((engine_source_read(&request, extent, &volume) == 0L) && (extent[1] == 3ULL) && (volume != 0),
          "a read needs no side, no offset and no parent");
    platform_cell_released(volume, platform_place_g_program_owner);
    EngineView view;
    EngineSampleRecord record;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &record, .bytes = sizeof(record), .val = 0);
    int loaded = 1;
    engine_view_release(0);
    check(!entry_view_opened(check_under(folder, "made.kcr"), 0, &record, &loaded, &error) && (loaded == 0),
          "a view needs a place");
    error = check_error();
    check(entry_view_opened(check_under(folder, "made.kcr"), &view, &record, &loaded, &error) && loaded &&
              (view.rank == 3u),
          "a crystal opens as its parent's elements");
    engine_view_release(&view);
}

static void check_periods(void)
{
    static unsigned short lanes[CHECK_VOXELS];
    for (unsigned int at = 0u; at < CHECK_VOXELS; at += 1u)
    {
        lanes[at] = (unsigned short)((at % 6u) * 100u);
    }
    EngineError error = check_error();
    PeriodMeasurement measurement;
    PeriodMargin heights[ENGINE_ARRAY_RANK];
    PeriodMargin band[2u * ENGINE_ARRAY_RANK * 8u];
    static unsigned long long agreement[CHECK_VOXELS];
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
    request.lanes = lanes;
    request.rank = 2u;
    request.extent[0] = 24ULL;
    request.extent[1] = 30ULL;
    request.draws = 4ULL;
    request.measurement = &measurement;
    request.agreement = agreement;
    request.agreement_capacity = CHECK_VOXELS;
    request.band = band;
    request.band_capacity = sizeof(band) / sizeof(band[0]);
    request.error = &error;
    check((period_read(&request) == 0L) && (measurement.axis[1].period == 6ULL), "a field of period 6 reads as 6");
    VerbaLinea line = check_line();
    check(period_print(&measurement, &line) && check_line_has(&line, "period 6"), "a measurement prints");
    line = mmgr_line_over(s_text, 40u);
    check(!period_print(&measurement, &line) && !period_print(0, &line) && !period_print(&measurement, 0),
          "a print needs its room");
    check((period_draw(&request, 0ULL, heights) == 0L) && (heights[1].denominator != 0ULL),
          "one draw gives its heights");
    check((period_draw(0, 0ULL, heights) != 0L) && (period_draw(&request, 0ULL, 0) != 0L) && (period_read(0) != 0L),
          "a draw needs a request and its heights");
    check((period_reserve_bytes(0ULL, 1ULL) == 0ULL) && (period_reserve_bytes(1ULL << 33u, 1ULL) == 0ULL) &&
              (period_reserve_bytes(CHECK_VOXELS, 1ULL) >= (CHECK_VOXELS * sizeof(unsigned short))),
          "the bytes that a read keeps count its lanes");
    // each of these requests has one word that no request can have
    PeriodRequest broken = request;
    broken.error = 0;
    check((period_read(&broken) != 0L) && (period_draw(&broken, 0ULL, heights) != 0L), "a request needs an error");
    broken = request;
    broken.lanes = 0;
    check((period_read(&broken) != 0L) && (period_draw(&broken, 0ULL, heights) != 0L), "a request needs its lanes");
    broken = request;
    broken.measurement = 0;
    check(period_read(&broken) != 0L, "a read needs a measurement");
    static const unsigned int RANKS[2] = {0u, ENGINE_ARRAY_RANK + 1u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        broken = request;
        broken.rank = RANKS[at];
        check((period_read(&broken) != 0L) && (period_draw(&broken, 0ULL, heights) != 0L),
              "a rank past its bound is refused");
    }
    static const unsigned long long EXTENTS[2] = {0ULL, 1ULL << 32u};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        broken = request;
        broken.extent[0] = EXTENTS[at];
        check(period_read(&broken) != 0L, "an extent past its bound is refused");
    }
    broken = request;
    broken.agreement_capacity = 1ULL;
    check(period_read(&broken) != 0L, "an agreement past its room is refused");
    broken = request;
    broken.band_capacity = 1ULL;
    check(period_read(&broken) != 0L, "a band past its room is refused");
    // a read takes its draws, or the heights of draws made before it, and never both or neither
    broken = request;
    broken.draws = 0ULL;
    check(period_read(&broken) != 0L, "a read of no draw and no height is refused");
    broken.null_top = heights;
    check((period_read(&broken) == 0L) && (measurement.axis[1].period == 6ULL),
          "a read takes the heights of its draws");
    broken.draws = 4ULL;
    check(period_read(&broken) != 0L, "a read of draws and of heights is refused");
    broken.null_top = 0;
    broken.draws = ~0ULL;
    check(period_read(&broken) != 0L, "a count of draws past its bound is refused");
    // one voxel alone has no pair
    broken = request;
    broken.rank = 1u;
    broken.extent[0] = 1ULL;
    broken.draws = 1ULL;
    broken.band = 0;
    broken.agreement = 0;
    check((period_read(&broken) == 0L) && (period_draw(&broken, 0ULL, heights) == 0L), "one voxel has no period");
}

int program_main(int argc, char **argv)
{
    if (argc != 3)
    {
        return 2;
    }
    const char *const files = argv[1];
    const char *const folder = argv[2];
    check_latch();
    check_folders(folder);
    check_tools(files);
    check_listings(files, folder);
    check_graphs(files);
    check_reports();
    check_bits();
    check_elements("tzyx", 4u, 1u, ENGINE_ELEMENT_UNSIGNED, "bytes come back");
    check_elements("tzyx", 4u, 1u, ENGINE_ELEMENT_SIGNED, "signed bytes come back");
    check_elements("xyz", 3u, 2u, ENGINE_ELEMENT_SIGNED, "signed words come back in the order x y z");
    check_elements("zcyx", 4u, 2u, ENGINE_ELEMENT_UNSIGNED, "words come back with one channel");
    check_elements("yx", 2u, 4u, ENGINE_ELEMENT_FLOAT, "floats come back");
    check_elements("tz", 2u, 8u, ENGINE_ELEMENT_SIGNED, "signed words of 64 bits come back with no x axis");
    check_sources(files, folder);
    check_periods();
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  entry_calls_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
