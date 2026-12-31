// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// The copies that bounds_check.py tries itself on at each run. It must find the first three, which have no bound, and
// pass the last one. No build compiles this file.

static void planted_call(char *out, const char *text, int more)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = text,
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR));
}

static void planted_name(char *out, const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = text, .bytes = length + 1u);
}

static void planted_record(char *out, const char *text)
{
    memor.cpy(&(MemoriaCfg){
        .dst = out, .src = text, .bytes = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})});
}

static void planted_bound(char *out, const char *text)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = text, .bytes = 8u);
}
