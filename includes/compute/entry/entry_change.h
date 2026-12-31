// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_change.h: the changes of a shard's parent. A shard holds its crystals, then its construction set. Each write to
// a file of the parent through a mount is one part more on top of them (ksh.h, KSH_PART_CHANGE). The crystals stay as
// they are, and the files of the parent are the bridge's files with each change put in, the oldest first.
//
// A change is four words of 8 bytes, the low byte first: its kind, the member that it changes, its place and its count.
// Then come its bytes, and last its signum of 32 bytes. The signum is the hash of the signum before it, the words and
// the bytes. The first one takes the hash of the construction set as the signum before it. The loss or the move of a
// change thus breaks each signum after it, and so does a change of another shard.
//
// theory/noise_catalog/NoiseCatalog/Stack.lean proves what the changes give a reader.
#ifndef ENTRY_CHANGE_H
#define ENTRY_CHANGE_H

#include "entry_crystal.h"
#include "file_defs/krep/krep.h"
#include "file_defs/ksh/ksh.h"

#ifdef __cplusplus
extern "C"
{
#endif

// The kinds of a change. A write puts its bytes at its place, and a gap before them reads as 0. A resize gives the
// member as many bytes as its place says and has no bytes of its own
#define ENTRY_CHANGE_WRITE 1ULL
#define ENTRY_CHANGE_RESIZE 2ULL

#define ENTRY_CHANGE_WORDS 4u
#define ENTRY_CHANGE_HEAD_BYTES 32ULL

    typedef struct
    {
        unsigned long long kind;
        unsigned long long member;
        unsigned long long at;
        unsigned long long count;
    } EntryChange;

    // The parts of a shard, read from its tags. `set` is the place of the construction set. The crystals come before
    // it, and `set` thus counts them too. Every part after it is a change. entry_parts_given gives the cell of the
    // parts back
    typedef struct
    {
        KrepShardPart *parts;
        unsigned long long count;
        unsigned long long set;
        unsigned int parent;
    } EntryParts;

    // the parts of the shard at `shard`. 1, or 0 with the error set where the shard has no construction set or another
    // part than a change after it
    int entry_parts_read(const char *shard, EntryParts *parts, EngineError *error);

    void entry_parts_given(EntryParts *parts);

    // the construction set of the shard read into `side`, which krep_side_release gives back. 1, or 0 with the error
    // set
    int entry_parts_side(const char *shard, const EntryParts *parts, EngineSideBytes *side, EngineError *error);

    // What entry_changes_walked calls for each change, its bytes after the check of its signum. 1 goes on, and 0 stops
    // the walk
    typedef int (*EntryChangeHeard)(void *context, const EntryChange *change, const unsigned char *bytes);

    // Every change of the shard, the oldest first, each checked against its signum. `last` takes the last signum, which
    // the next change needs. `each` can be EMBED_NULL. 1, or 0 with the error set
    int entry_changes_walked(const char *shard, const EntryParts *parts, EntryChangeHeard each, void *context,
                             EngineSignum *last, EngineError *error);

    // Every change of the shard put into the files that the bridge wrote under `folder`, whose names are in `side`.
    // With EMBED_NULL `folder` the call checks each signum and writes nothing. The caller removes the files where the
    // call fails, as a file with some of its changes is no file of the parent. 1, or 0 with the error set
    int entry_changes_filed(const char *shard, const EntryParts *parts, const EngineSideBytes *side, const char *folder,
                            EngineError *error);

    // the count of the changes of the shard, or 0 where its parts do not read
    unsigned long long entry_changes_counted(const char *shard);

    // `change` with its `bytes` pushed on the shard that krep_shard_resumed opened. `last` holds the signum before it
    // and takes its own. 1, or 0 with the error set and `last` as it was
    int entry_change_pushed(const char *shard, const EntryChange *change, const unsigned char *bytes,
                            EngineSignum *last, EngineError *error);

    // `change` put into the file at `path`. 1, or 0 with the error set
    int entry_change_placed(const char *path, const EntryChange *change, const unsigned char *bytes,
                            EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
