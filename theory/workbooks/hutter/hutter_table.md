# The hutter table

**Purpose:** Hold every experiment on enwik9 in a block, beside the part of fx2-cmix it answers to and the job that part does. Each experiment names how a run measures it and what decides it.

**Scope:** The front end (the XML into streams) and the predictor and coder. The reference is fx2-cmix with its transformer, as its source and writeup give it. Measurements come from [ledger.md](ledger.md). Statuses follow [README.md](README.md).

## The rules this work keeps to

| rule | what it says | where it comes from |
|---|---|---|
| **R1. No neural model** | a neural model is a model that is not universal. No LSTM, no transformer, no mixer whose weights move by gradient, online or offline, and no weights trained offline and shipped. A part counts, keeps a state, or follows a fixed rule | this work |
| **R2. One core, 70,000/T hours** | the compressor and the decompressor each run in under 70,000/T hours, T the machine's Geekbench 5 score, on one x86 core with no GPU: about 49 hours on the prize's test machine, T about 1,427 | the prize's rules, hutter1.net/prize/hrules.htm |
| **R3. 10 GB of RAM** | every table and the stream fit in 10 GB together, with at most 100 GB of temporary disk | the prize's rules, hutter1.net/prize/hrules.htm |
| **R4. Every step comes back** | each front end step has an exact inverse, and every run decodes byte for byte | this work |

## The measure

**H0. The coder against the model.** Exact arithmetic coding spends at most ⌈Σ −log₂ p⌉ + 1 bits over a whole stream (C13 of [the compression table](../compression/compression_table.md)). The size a predictor gives is therefore Σ −log₂ p over the stream, to within 2 bits, and its measure needs no coder. A 32-bit coder adds its own rounding on top, and P10 measures that apart.

## The parts of fx2-cmix and the job each does

### The front end

| part | what it does | source |
|---|---|---|
| split | cuts enwik9 at fixed line numbers into intro (29 lines), main and coda | `readalike_prepr/misc.h` |
| article order | puts the 243,425 pages in the order of `new_article_order`. The list numbers pages that are not redirects. Redirects and unlisted pages go at the end. The decoder sorts by `<id>`, and the file stores no inverse | `readalike_prepr/article_reorder.h` |
| XML split | the header fields of each page go to a header stream: the id as its change from the last, the timestamp as year since 2001, month × 31 + day, and the second in the day. The language links at the end of an article go to a lang stream | `readalike_prepr/phda9_preprocess.h`, `encode_txt_wit` |
| entities | `&amp;`, `&quot;`, `&lt;`, `&gt;` become one byte, and so do `&nbsp;`, `&ndash;`, `&mdash;` behind `&amp;`. `&#N;` above 255 becomes byte 5 and the UTF-8 of N | the same, `hent` to `hent5` |
| bracket runs | on every line, runs of 1 and 2 of `{ } [ ] &` change places | the same, `hent9` |
| dictionary | english.dic, 44,515 words: 80 codes of one byte, 3,840 of two, 40,960 of three. Marks 0x40 capital, 0x07 upper, 0x06 end of upper, 0x0C escape. A word not in the list and longer than 7 letters takes its longest listed suffix, or prefix, of 7 letters or more. Then a fixed swap of bytes. The stream holds 205 distinct bytes | `preprocess/dictionary.cpp`, `preprocessor.cpp` |
| pretrain | english.dic goes through the models that count before the stream does | `preprocessor.cpp`, `Pretrain` |

### The models that count

| part | what it keeps | source |
|---|---|---|
| fxcm | 32 hashed context tables, each slot a bit-history state; an adaptive map per context turns a state into a chance. 7 small direct tables, a run map, 3 state maps, a sparse match. Its contexts come from a parse of the wiki text: the word, its stem and type, the sentence and paragraph, the column and the cell above, the bracket, quote and first character, HTML tags, and each byte cut to 2, 3 and 4 bits. It decodes the dictionary codes back into words to form them | `models/fxcmv1.cpp` |
| PPMD | order 25, a byte distribution. Its memory is 14,000 MB (`SASize << 20`), over R3 unless it maps to disk | `models/ppmd.cpp` |
| bracket | a stack of open brackets and quotes, and per bracket and distance a count of how often the close comes next | `models/bracket.cpp` |
| direct and indirect | a context to a bit-history state, then a chance per state moved by 1/delta. 10 sparse word contexts, a bracket context, and 4 contexts of the bytes that followed earlier occurrences | `models/indirect.h`, `predictor.cpp` |
| match | 10 models: 5 keyed by word contexts, 5 by the last 8, 8, 4, 3 and 2 bytes. The chance goes by match length, from counts | `models/match.cpp` |
| APM and SSE | 6 APMs in fxcm and an SSE at the end: a chance and a context to a table of counted bins | `models/fxcmv1.cpp`, `mixer/sse.cpp` |
| coder | binary arithmetic, 32-bit, the chance in 16 bits | `coder/encoder.cpp` |

### The neural parts, and the job each does

| part | what it is | its job | the experiments that do the job under R1 |
|---|---|---|---|
| fxcm's mixers | 10 integer mixers, their weight sets chosen by context, and a final mixer with a helper, all trained by gradient | weight about 500 model outputs into one chance | P2 to P5 |
| the mixer layers | 23 float mixers, each chosen by a context, and one mixer over them, trained by gradient | weight fxcm and every other model into the final chance | P2 to P5 |
| the byte model | an LSTM of 200 cells trained online in fx2-cmix; a transformer of 6 million weights trained offline in this tarball. It reads PPMD's distribution and the bytes so far, and gives a byte distribution as one input. A chance of exactly 0 or 1 from it takes the place of the final chance | a long-range byte prediction | P6 to P8 |

The writeup states 0.911 nats a byte for the transformer alone and 1.23 for the LSTM. No run here measures either.

## The experiments

### Block F: the front end

kcr (`kcr_bytes_check`) judges each F row. It codes blocks of 2 MiB apart. kcr misjudges a step whose gain is reach across the file, such as article order. F9 judges them again under the predictor.

| id | what | how measured | what decides it | status | waits on |
|---|---|---|---|---|---|
| F1 | the XML into 12 streams: title, id changes, revision, time, user, user id, comment, limits, text, language links, flags, and pages that do not rebuild | each stream through kcr on enwik8, summed, against enwik8 through kcr | the sum under the whole | measured: 30,759,339 bytes against 31,504,890 (ledger) | none |
| F2 | the word list by savings: 45,000 words, codes of 1 to 3 bytes from 0x80, marks 01 and 02 for case, 03 and 04 for raw high bytes | the words step on whole enwik8 through kcr | the size under enwik8 alone | measured: 25,676,032 bytes (ledger) | none |
| F3 | F1 then F2 | the streams through kcr | the size under F1 and F2 apart | measured: 25,001,600 bytes (ledger) | none |
| F4 | F3 and the bracket runs | the same | the size under F3 | measured: 24,753,403 bytes (ledger) | none |
| F5 | F4 under page orders r, c and rc | the same | the size under F4, the id stream's cost counted | measured: 24,744,917, 24,442,757 and 24,434,576 bytes (ledger) | none |
| F6 | english.dic and its byte swap in place of F2's list | F4 with each list, through kcr and then under P | the size, with the list's own bytes counted | measured through kcr: 24,084,206 bytes against 24,753,403 over every stream, links left raw, since english.dic makes them larger (ledger). Not yet under P | P2, for the size under the predictor |
| F6a | what each property of english.dic is worth: its order of like words, its code bytes clear of the ASCII letters, and its byte swap and escapes clear of the marks | english.dic in its own order against the same words in order of savings, and each property taken out alone, through kcr | the bytes each property takes | measured in part: the order inside the tiers is worth 237,495 bytes of text against alphabetical order, 194,950 over every stream; a word web walk wins back 57,175, and the exchange of word classes in blocks of 80, grouped under tier 3's first code bytes, over a window of 6 words, with each tier-3 class aligned to a run of 80 places: kcr only: 23,919,312 bytes, 164,894 under english.dic over every stream with the list counted; under v12 on 4,000,000 bytes, +3,241 (ledger) | a list chosen under the predictor; the words and tiers by counts; the code bytes and the escapes |
| F7 | fx2-cmix's `new_article_order` on enwik9 | F6 under that order, through kcr | the size, with the list's own bytes counted | measured on enwik8: 23,158,954 bytes against 24,084,206 in id order, the list not counted (ledger). The list comes from an outside embedding model, t-SNE and k-means, run offline | the list's own coded size, for enwik9 |
| F7a | an order of like pages from counts alone, with no list: shared words or shared links between pages | F6 under that order, through kcr | the size against rc (23,774,151) and fx2-cmix's list (23,158,954) | measured on enwik8, the word web over link targets, titles and words picked by key share: 23,280,464 bytes, 121,510 above fx2-cmix's list, whose own coded size is 326,488 (ledger) | the enwik9 run, for the totals with the list charged |
| F7b | the rule sort of `manual-sort.ipynb` on its own: hndis, geodis, disambiguation, Image: titles and census text to the end | F6 under id order with that sort, through kcr | the size against id order | theory | none |
| F8 | entities to single bytes | F4 with and without it | the size; about 43,000 entities, about 285,000 bytes, are left in enwik8's text after F1 (ledger) | measured through kcr: the 25 most used named entities to a byte each, 24,070,138 bytes, 14,068 under F6; numeric entities refuted (ledger) | the same under the predictor |
| F9 | F1 to F8 again under the predictor | Σ −log₂ p (H0) over each stream | the sizes under kcr's, step by step | theory | P2 |

### Block P: the predictor and the coder

H0 measures each P row on enwik8 after F4, as the bytes Σ −log₂ p / 8. Every model that counts comes back exactly in the decoder, because it reads only bits that the coder already wrote.

| id | what | how measured | what decides it | status | waits on |
|---|---|---|---|---|---|
| P1 | each model that counts, alone: hashed contexts of the last 1, 2, 3, 4, 5, 6 and 8 bytes with bit-history states and adaptive maps; word, word pair and word triple; sparse; column; bracket; indirect; match; PPMD of order 25 | H0 per model | each model's size; the smallest is the reference for P2 to P5 | measured on two 4,000,000-byte slices for orders 0 to 6 and 8, word, word pair, column, sparse and match, under three counter rules: order 2 is the smallest, 2,068,429 and 1,925,146 bytes (ledger) | bit-history states, word triple, bracket, indirect, PPMD |
| P2 | weighting A, fixed back-off: the longest context whose slot has seen at least k bits, then shorter, then a chain of APMs keyed by order, match length and place in the word | H0, over k | the size under P1's smallest | measured on two slices: k = 2 with APMs by order and by match length, 1,854,775 and 1,737,760 bytes, under P1's smallest (ledger) | the APM by place in the word |
| P3 | weighting B, joint count tables: two chances cut to about 24 levels each, a cell per context and pair of levels counting 0s and 1s, in a binary tree over the inputs | H0 | the size under P2 | measured on two slices, keyed by the byte so far: 1,715,782 and 1,589,932 bytes, the least of P2 to P5, under xz -9e and kcr on both; keyed by order as well, refuted (ledger) | the full text |
| P4 | weighting C1, least cost: in each context, each model's coding cost, a decayed sum of −log₂ p, and the model of least cost codes the bit | H0 | the size under P2 | refuted on two slices: at best 1,996,916 and 1,845,635 bytes, above P2 (ledger) | none |
| P5 | weighting C2, 2^(−cost): each model weighted by 2^(−its cost) in that context | H0 | the size under P4 | measured on two slices: decay 1/16, by the byte so far, in stretch, 1,842,887 and 1,694,596 bytes, under P4 and P2, above P3; with no decay, refuted (ledger) | none |
| P6 | a word model: counts of word sequences of 1 to 4 words over the dictionary codes, smoothed by Kneser-Ney's fixed discounts; at the start of a code, the next-word distribution split into bit chances | H0 with and without it under the best of P2 to P5 | the size it takes off | theory | F6, P2 |
| P7 | an article cache: counts of the words already used in the article | the same | the same | theory | P6 |
| P8 | a long match with several candidates | the same | the same | theory | P2 |
| P9 | pretrain: english.dic through the models that count before the stream | the same | the same | measured on a slice: fx2-cmix's `Pretrain`, english.dic with each newline as a space before the stream, takes 1,988 off v28's best, 0.14% (ledger) | none |
| P10 | the 32-bit coder against H0 | the coded bytes against Σ −log₂ p / 8 on enwik8 | the rounding loss in bytes | measured on a slice: 517 bytes over Σ −log₂ p / 8 on 4,000,000 bytes, 0.035% (ledger) | none |
| P11 | memory: each chosen model's tables and the stream inside R3 | the bytes each table takes, summed | the sum under 10 GB | theory | P2 |
| P12 | a correction by counts of the last chance, after Midicoth (arXiv 2603.08771): per cell of longest order, byte so far and stretch bin, the sums of chance, bit, count and squared error; the chance moves by the mean error, cut where the error is small against its noise, and not at all under 10 counts | H0, 1 and 2 steps | the size under the best of P3 and P5 | measured on a slice: a step by the longest order takes 5,350 off; the mean of it and a step by the last byte takes 7,871 off, to 1,454,707 bytes (ledger) | none |
| P13 | the switching of Context Tree Switching (arXiv 1111.3182) in place of P5's fixed decay: each weight takes the rate 1/n of a switch to any other model. No hand chooses the decay | H0 | the size under P5 | refuted on a slice: each rate codes worse than P5, the best by 16,930 (ledger) | none |
| P14 | universal share (arXiv 0802.2015, 1311.6536): a mixture over every switch rate at once, in place of P13's one rate; here Bayes' rule over the rates 1/n, 1/1024, 1/128 and 1/16 | H0 | the size under P13 | refuted on a slice: 1,633,356 against P5's 1,616,426 (ledger) | none |

### Not so

| id | what | the reason | status |
|---|---|---|---|
| X1 | a mixer whose weights move by gradient, as fxcm's 10 and the 24 of the mixer layers | breaks R1 | not so |
| X2 | an LSTM byte model trained online | breaks R1 | not so |
| X3 | a transformer whose weights are trained offline and shipped | breaks R1 | not so |
| X4 | PPMD at fx2-cmix's 14,000 MB in RAM | 14,000 × 2^20 bytes is 14,680,064,000, over R3 before any other table | not so |
