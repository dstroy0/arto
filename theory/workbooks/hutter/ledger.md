# Ledger

**Purpose:** Every measurement on enwik8 and enwik9, in the order of its run, with the samples it ran on, the number, and what it settled. The ledger takes no result twice and quotes none without its run.
**Scope:** runs of the front end and the coders on enwik9 (MD5 `e206c3450ac99950df65bf70ef61a12d`), enwik8 (its first 10^8 bytes), and the slice of its first 4,000,000 bytes. Ids are those of [hutter_table.md](hutter_table.md).

## 2026-12-23

### General compressors on enwik9

| coder | bytes | time | settles |
|---|---|---|---|
| bzip2 -9 | 253,977,891 | 227 s | a reference, not a bound |
| xz -9e | 211,776,220 | 1,332 s | a reference |
| zstd --ultra -22 --long=30 | 211,517,393 | 1,497 s | a reference |
| brotli -q 11 -w 24 | 223,345,663 | 3,467 s | a reference |

### The slice: the first 4,000,000 bytes of enwik9

| coder | bytes | settles |
|---|---|---|
| xz -9e | 1,129,696 | a reference |
| kcr, bytes | 1,255,060 | kcr over plain text sits 11% above xz on the slice |

### The word lists

| what | result | settles |
|---|---|---|
| `build/hutter/their_list.txt` against fx2-cmix's `dictionary/english.dic` | equal byte for byte over 411,995 bytes; english.dic holds one more byte, the newline after its last word, `yorkist`. Both hold the same 44,515 words in the same order | proved by cmp: the list is english.dic |
| the word step by savings, a pass in Python and a pass in C of its own design, on whole enwik8 | 57,497,153 bytes against 57,497,090 before kcr | two passes of the one idea, 63 bytes apart; neither is a port of the other |
| the same two outputs through kcr | 25,674,696 bytes from the Python pass, 25,676,032 from the C pass | a reference for F2 |

### Block F through kcr on enwik8

Each stream through `kcr_bytes_check`, every block back byte for byte, the streams of a way summed.

| id | way | bytes | settles |
|---|---|---|---|
| | enwik8 alone | 31,504,890 | the reference |
| F2 | words alone | 25,676,032 | measured: 5,828,858 under enwik8 |
| F1 | split alone | 30,759,339 | measured: 745,551 under enwik8 |
| F3 | split and words | 25,001,600 | measured: 674,432 under words alone |
| F4 | split, words and bracket runs | 24,753,403 | measured: 248,197 under F3 |
| F5 | order r | 24,744,917 | measured: 8,486 under F4 |
| F5 | order c | 24,442,757 | measured: 310,646 under F4 |
| F5 | order rc | 24,434,576 | measured: 318,827 under F4. The id stream costs 15,855 bytes more and the text 323,455 less |

The article text alone: 29,848,250 bytes after F1, 23,950,456 after the words, 23,702,259 after the bracket runs, and 23,378,804 under order rc.

Entities left in enwik8's text after F1: about 43,000 (`&nbsp;` 10,961, `&ndash;` 7,875, `&mdash;` 5,949), about 285,000 bytes. This is the count F8 answers to.

kcr judges the F rows. It codes blocks of 2 MiB apart. F9 judges them again under the predictor.

### F6: english.dic against the word list by savings, through kcr on enwik8

The dictionary step in C on the platform follows `Dictionary::Encode`, `EncodeSubstring` and `AddToBuffer` of fx2-cmix with the byte swap: 44,515 words, the longest 58 letters. Its round trip comes back byte for byte on enwik8. It also comes back on the split's text, title, comment and links. The count takes english.dic at its own kcr size, 153,232 bytes, and the list by savings at its own.

| way | the list by savings | english.dic | english.dic saves |
|---|---|---|---|
| the dictionary over all of enwik8 | 25,676,032 | 25,038,001 | 638,031 |
| split, bracket runs and dictionary, every stream | 24,753,403 | 24,084,206 | 669,197 |
| the article text alone, split, bracket runs and dictionary | 23,702,259 | 23,059,625 | 642,634 |

| what | bytes | settles |
|---|---|---|
| enwik8 through english.dic alone, before and after kcr | 61,593,203 and 24,884,769 | the dictionary with no split |
| the article text, bracket runs then english.dic, before and after kcr | 52,441,626 and 23,059,625 | the bracket runs go first, since the byte swap moves `{` and `}` to `P` and `R` |
| the article text, english.dic with no bracket runs, after kcr | 23,306,907 | the bracket runs are worth 247,282 bytes under english.dic |
| titles under english.dic, against the list by savings | 51,415 against 55,192 | english.dic wins on titles |
| comments under english.dic, against the list by savings | 81,608 against 83,244 | english.dic wins on comments |
| language links under english.dic, against links raw | 619,258 against 584,136 | refuted for links: the suffix and prefix rule and the escapes cost more than they take on links in other languages. The sum above leaves links raw |
| the other 8 streams: id, revision, time, user, user id, limits, flags, pages that do not rebuild | 154,190 in all | unchanged by the dictionary |

Settles: measured. english.dic takes 669,197 bytes off F4 over every stream with links raw. No run measures why it wins. Three things it does that the list by savings does not: its order puts like words together, and like words share a first code byte. Its code bytes avoid the ASCII letters; and its byte swap and escapes avoid the marks. Each one's worth is open.

### F7: page order, through kcr on enwik8

The order step follows `reorder()` of `article_reorder.h`. The list numbers the pages that are not redirects, from 0. A redirect is a page whose text line starts with `#REDIRECT`, `#redirect`, `#Redirect`, `#REdirect` or `{{softredirect`. Pages off the list follow in their own order. The decoder sorts by id, and the file stores no inverse list.

enwik8 is the first 12,346 pages of enwik9; 8,676 of its 8,679 pages that are not redirects are on the list, kept in list order. Then split, bracket runs, english.dic on text, title and comment, links raw, kcr over all 12 streams, english.dic counted at 153,232 bytes.

| order | every stream | text | id stream |
|---|---|---|---|
| ids, as in the dump (F6) | 24,084,206 | 23,059,625 | 1,901 |
| fx2-cmix's `new_article_order` | 23,158,954 | 22,153,370 | 16,715 |
| order rc: redirects first, then by first category | 23,774,151 | 22,745,679 | 17,756 |

Settles: measured. The id order gives F6's 24,084,206 again exactly. fx2-cmix's list takes 925,252 bytes off the id order and 615,197 off rc. This count leaves out the list's own size: `new_article_order` is 172,277 lines. Its coded size ships in the decompressor, and the enwik9 total charges it.

The coder kcr codes blocks of 2 MiB apart. It therefore rewards like pages side by side more than one long context would.

Where the list comes from, read from `src/article_order/`. `embeddings.ipynb` sends each article's title and first 4,000 characters, multi-line templates cut, to an outside embedding model (Voyage AI, voyage-large-2-instruct). A t-SNE takes each article to one number. `kmeans.ipynb` makes k-means groups of that number, the article count over 80 of them, each group sorted by article number, the groups in t-SNE order.

`manual-sort.ipynb` then moves five classes to the end, in turn: hndis pages, geodis pages, disambiguation pages, Image: titles and census text. Census text is a page whose text cites the United States Census Bureau. Each class keeps the list's order. The first three steps are a neural model run offline; the list ships as data, and the decompressor runs no model.

### F6a, part one: what english.dic's order is worth, through kcr on enwik8

Id order, the front end of F6. Each list keeps english.dic's words and its three tiers (places 0 to 79, 80 to 3,919, the rest) and changes only the order inside a tier. Each row counts the list at its own kcr size, and all text comes back through `fx2dict back`. The word web runs `includes/instrument/word_web/word_web_corpus.c` unchanged; its neighbor pairs come from `elu.text`, words of the list only, a gap of at most 2 bytes, broken at newlines.

| list | every stream | text | list |
|---|---|---|---|
| english.dic as shipped | 24,084,206 | 23,059,625 | 153,232 |
| alphabetical inside each tier | 24,279,156 | 23,297,120 | 111,391 |
| word web walk: 8 right and 8 left neighbors as keys, keys in at most 64 words, shape edges in | 24,262,327 | 23,239,945 | 149,860 |
| the same, shape edges out | 24,303,349 | 23,263,053 | 167,670 |
| the same, shape edges out, the next word by key share | 24,339,860 | 23,294,627 | 172,398 |
| 16 neighbors, keys in at most 256 words, shape edges out, by key share | 24,315,149 | 23,269,959 | 172,309 |

Settles: measured. english.dic's order inside its tiers is worth 237,495 bytes of text against alphabetical order. The alphabetical list is 41,841 bytes smaller: 195,654 net on text and list, and 194,950 over every stream. The best word web walk wins back 57,175 of the 237,495; the measure refutes a greedy walk as the way to rebuild the order.

Under english.dic's code layout each run of 80 places shares its first code byte. What pays is therefore blocks of 80 words used in like contexts. Its second tier groups words by part of speech, and its third by topic, alphabetical inside a topic.

### F6a, part two: blocks of 80 from the exchange of word classes

The setup of part one. The exchange of word classes of Kneser and Ney (1993), on exact counts of word pairs in `elu.text`. Tier 2 has 48 classes and tier 3 has 512, one for each run of 80 places that shares a code byte. Tier 1 and the class of other words do not move.

Each move takes the class that most raises Σ N(c,d) log N(c,d) − Σ N_left(c) log N_left(c) − Σ N_right(d) log N_right(d). Each log comes from an integer table of log2 in units of 2^−32. The start is alphabetical inside each tier, and the words go in letter order. english.dic's own order therefore does not go in. Each class goes out in turn.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| alphabetical inside each tier | 24,279,156 | 23,297,120 | 111,391 |
| word web walk, the best of part one | 24,262,327 | 23,239,945 | 149,860 |
| class exchange, 12 free passes, the words of a class by count | 24,213,896 | 23,171,960 | 170,093 |
| the same, the words of a class by letters | 24,235,632 | 23,198,556 | 165,265 |
| 12 free passes, then 12 passes of at most 80 words a class, by count | **24,194,646** | 23,151,791 | 171,153 |

Settles: measured. The exchange wins back 125,160 bytes of text free and 145,329 capped, 61% of the 237,495 that english.dic's order is worth. It uses exact counts and learns no weight. The capped list is still 110,440 bytes behind english.dic over every stream: 92,166 in the text and 17,921 in the list. The measure refutes letters inside a class: the list falls by 4,828 and the text rises by 26,596. A run takes 47 s and 484 MB on the Pi; the free passes fall from 42,215 moves to 1,070, the capped ones to 309.

### F6a, part three: groups of classes, and a window of pairs

The setup of part two, with two changes. Tier 3's 512 classes go into 16 groups of 32, one for each first code byte. The same exchange makes the groups one level up, on class pair counts: 8 free passes, then capped ones. Each word also pairs with each of the W words before it. The chain breaks at a newline or at a gap of more than 2 bytes. Every list holds english.dic's words and tiers, every text comes back byte for byte, and each list counts at its own kcr size.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| capped, W = 1, no groups (part two) | 24,194,646 | 23,151,791 | 171,153 |
| and groups, W = 1 (2,207,909 pairs) | 24,178,299 | 23,137,820 | 168,950 |
| W = 2 (4,281,989 pairs) | 24,144,352 | 23,104,102 | 168,623 |
| W = 3 (6,050,034 pairs) | 24,122,636 | 23,082,425 | 168,587 |
| W = 4 (7,466,001 pairs) | 24,116,959 | 23,077,352 | 167,972 |
| W = 6 (9,677,867 pairs) | **24,089,999** | **23,050,774** | 167,793 |
| W = 8 (11,347,157 pairs) | 24,103,156 | 23,064,770 | 166,649 |

Settles: measured. At W = 6 the list from counts codes the text 8,851 bytes smaller than english.dic does. Over every stream it is 5,793 bytes behind: its list is 14,561 bytes larger, the text 8,851 smaller, and the other streams 83 larger. W is a sweep on enwik8, and enwik9 takes its own sweep. Two questions stay open: the cost of the list itself, and which words the list holds and in which tier.

### F6a, part four: classes aligned to the runs of 80

The W = 6 list of part three, with each short tier-3 class filled up to 80 places. The fill is 365 words that the text does not hold: `zqx` and three letters, each with 0 uses in `elu.text`. Each class then begins on a run of 80 places, and those places share the first two code bytes. Without the fill, one short class moves every later class off those runs. The list is then 44,880 places, fx2-cmix's code space of 80 + 3,840 + 40,960. The text before kcr is 52,441,626 bytes in every row: the codes keep their lengths and change only their bytes.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| class exchange, W = 6, groups, capped (part three) | 24,089,999 | 23,050,774 | 167,793 |
| the same, tier-3 classes aligned to 80 | **23,919,312** | **22,880,358** | 168,572 |

Settles: measured. The aligned list beats english.dic by 179,267 bytes of text and by 164,894 over every stream. Its list is 15,340 larger, of which the fillers take 779, and the other streams are 967 smaller. The words and tiers of english.dic stay. The grouping comes from exact pair counts over a window of 6 words, by an exchange in integers, and learns no weight. Whether the gain holds under the predictor waits on the aligned text stream.

Under the predictor, v12, on the first 4,000,000 bytes of each text stream. The aligned list's text is `f6a_text_classes.x`, sha256 `e194328d…f1b5a844`, and its list `f6a_classes.dic`, sha256 `89d0fb90…2cdeb790`:

| what | english.dic's text | the aligned list's text | change |
|---|---|---|---|
| xz -9e | 1,783,344 | 1,771,996 | −11,348 |
| kcr | 1,766,466 | 1,752,076 | −14,390 |
| P1 order 2 | 1,927,325 | 1,930,736 | +3,411 |
| P1 word | 2,438,380 | 2,436,140 | −2,240 |
| P2 back-off k = 2, APMs | 1,698,727 | 1,698,719 | −8 |
| first tree | 1,506,658 | 1,509,744 | +3,086 |
| mean of the two trees | 1,485,347 | 1,488,433 | +3,086 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,470,804 | 1,474,045 | **+3,241** |

Settles: measured on the slice. The aligned list's gain under kcr does not hold under the predictor. On the same 4,000,000 bytes it is 14,390 bytes better under kcr and 3,241 worse under the predictor. A list that suits one coder does not suit the other by that fact. The choice of the list waits on a measure under the predictor itself.

### F6a: the words and tiers by counts, through kcr on enwik8

Two new choices of english.dic's words and tiers, each with the class layout of part four:

| list | every stream | text before kcr |
|---|---|---|
| the aligned class list of part four | 23,919,312 | 52,441,626 |
| the tiers chosen again by count × (letters − code bytes), greedy tier by tier | 24,067,631 | 53,713,595 |
| the words chosen by bytes saved, with fx2-cmix's tiers | 24,024,749 | 52,673,293 |

Settles: refuted, both. Each count misses fx2-cmix's matches of 7 or more letters at the start and the end inside longer words. Each therefore misjudges the uses of a word. A fair choice needs the use counts of fx2-cmix's own encoder.

### F6b, part one: the tiers by the encoder's own use counts

`fx2dict count` codes the files and writes how many codes each word of the list took. A code counts whole or as a start or end match of 7 or more letters. Its code output does not change, byte for byte.

`retier.c` then gives the 80 words of most uses 1 byte, the next 3,840 2 bytes and the rest 3, each tier in the list's own order. A word's matches do not hang on its tier, and each tier up saves 1 byte a use. For a fixed set of words, this order of tiers therefore writes the fewest bytes before a coder.

The count of uses runs over enwik8's text after the bracket runs, the titles and the comments, in id order. 40 of english.dic's words have no use in enwik8, and 98 words change tier. The re-tiered text is `f6b_text_usetier.x`, sha256 `c7097680…d9bab563`, and its list `f6b_usetier.dic`, sha256 `be7c2367…cc41b59c`.

| list | text before kcr | every stream, kcr | text, kcr | list, kcr |
|---|---|---|---|---|
| english.dic | 52,441,626 | 24,084,206 | 23,059,625 | 153,232 |
| english.dic re-tiered by uses | 52,328,561 | 24,100,243 | 23,075,591 | 153,273 |
| english.dic's words, the aligned class layout (F6a) | 52,441,626 | 23,919,312 | 22,880,358 | 168,572 |
| re-tiered by uses, the aligned class layout | 52,328,561 | **23,900,906** | 22,862,399 | 168,190 |

Settles: measured through kcr. The re-tier writes 113,065 bytes fewer before a coder. Under kcr alone it loses 16,037, as the moved words break english.dic's groups; with the aligned class layout it takes 18,406 off. The uses fit the data, and enwik9 takes its own count; the list ships in the decompressor.

### F6a and F6b under the predictor

v12 on the first 4,000,000 bytes of each list's text, all 4 lists in codes of the same lengths. And, for the re-tier, whose text is shorter, both streams cut at their first 64,254 lines, the same text in each (english.dic's 3,999,994 bytes, the re-tier's 3,993,356). The alphabetical text is `f6a_text_alpha.x`, sha256 `31c7361e…659f5781`; the unaligned class text `f6a_text_classes_unaligned.x`, sha256 `7adcf6ee…f309e817`.

| list | first tree | the best, chain to the last 2 and P5 | against english.dic |
|---|---|---|---|
| english.dic, 4,000,000 bytes | 1,506,658 | 1,470,804 | |
| alphabetical inside each tier | 1,536,925 | 1,500,576 | +29,772 |
| class list, W = 6, not aligned | 1,512,859 | 1,477,170 | +6,366 |
| class list, W = 6, aligned (F6a part four) | 1,509,744 | 1,474,045 | +3,241 |
| english.dic, 64,254 lines | 1,506,657 | 1,470,803 | |
| english.dic re-tiered by uses (F6b), 64,254 lines | 1,510,481 | 1,474,166 | +3,363 |

Settles: measured on the slice. english.dic's order inside its tiers matters to the predictor too: alphabetical order costs 29,772 bytes, 2.0%. The alignment to runs of 80 helps the class list under the predictor as well, by 3,125, yet the aligned list stays 3,241 behind english.dic. The predictor refutes the re-tier by uses: it is 3,363 worse, though its cut writes 6,638 bytes fewer. The moved words break english.dic's groups here as under kcr.

### F6c: the order inside each class, through kcr on enwik8

english.dic sets related forms side by side inside a class: benefit and benefits, up and down, him and them. Next places share the high bits of the code's last byte, 0x80 plus the place.

`CLS_SPLIT` in `dic_class.c` works on the aligned W = 6 list of F6a. It splits a class's places at the highest bit that varies. The first split is 0 to 63 against 64 to 79, then 0 to 31 against 32 to 63, and on down. The two halves trade pairs of words while a trade raises their likelihood as two classes. Each word's vector is its counts of left and right neighbor classes. Each round tries the 6 best single movers of each half and takes the best pair.

Each half then splits again. The words, the tiers, the classes and the groups are those of F6a aligned. Only the order inside a class changes. The option is off by default, and the aligned output does not change. The text is `f6c_text_split.x`, sha256 `03b3b3d1…10431265`, 52,441,626 bytes, and its list `f6c_split.dic`, sha256 `2166316b…ea6203c8`.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| F6a aligned | 23,919,312 | 22,880,358 | 168,572 |
| F6c, aligned and split | 23,983,147 | 22,943,999 | 168,275 |

Settles: measured through kcr, refuted there: the split is 63,835 worse than the aligned list.

### F6d: english.dic's classes, each in the order of its uses, through kcr on enwik8

A control that holds english.dic's words, tiers and classes of 80, and orders each class by the encoder's use counts, most first (`retier.c within`). The text is `f6d_text_engwithin.x`, sha256 `9161f061…41e4aee7`, 52,441,626 bytes, and its list `f6d_engwithin.dic`, sha256 `df16113a…831b542c`.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| english.dic, each class by uses (F6d) | 23,941,675 | 22,911,139 | 160,337 |
| F6a aligned, the class list by count | 23,919,312 | 22,880,358 | 168,572 |

Settles: measured through kcr. The order by uses inside english.dic's own classes takes 142,531 off. Most of F6a's gain under kcr is therefore that order and not the classes. The class list's own grouping is 30,781 better in the text.

### F6e: english.dic's classes, each in the order of the split, through kcr on enwik8

english.dic's classes of 80 kept exactly (`CLS_KEEP` in `dic_class.c`), and the order inside each class built again by F6c's split into halves. The words, the tiers and the classes are english.dic's, and only the place inside a class changes. The text is `f6e_text_engsplit.x`, sha256 `e808a821…2ad49e63`, 52,441,626 bytes, and its list `f6e_engsplit.dic`, sha256 `4be58a8d…8bd2f0e8`.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| english.dic's classes in the order of the split (F6e) | 23,993,844 | 22,963,058 | 159,928 |

Settles: measured through kcr, for the record; the predictor decides it.

Under v12 on the first 4,000,000 bytes, the same text in both:

| list | first tree | the best, chain to the last 2 and P5 |
|---|---|---|
| english.dic | 1,506,658 | 1,470,804 |
| english.dic's classes in the order of the split (F6e) | 1,504,716 | **1,468,836** |

Settles: measured on the slice. The split's order inside english.dic's own classes takes 1,968 bytes off english.dic, 0.13%, the first list to beat it under the predictor. Under kcr it is 90,362 better too. The order by neighbor counts carries more for the predictor than english.dic's own order inside the same classes.

### F6f: english.dic's classes in a scattered order, through kcr on enwik8

A control for the order of the classes. The words, tiers and classes of english.dic stay, each class in its own order. Only the order of the classes changes, by a fixed shuffle. Run p of tier 2 goes to (29 · p) mod 48, and run p of the 507 full runs of tier 3 to (301 · p) mod 507. Each step is coprime with its count.

Tier 1 and tier 3's last run of 35 words stay in place. The text is `f6f_text_scatter.x`, sha256 `2855a72e…3ca79d95`, 52,441,626 bytes, and its list `f6f_scatter.dic`, sha256 `205a60df…c04128a4`.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| english.dic's classes scattered (F6f) | 24,159,734 | 23,129,339 | 158,989 |

Settles: measured through kcr, for the record: the scatter costs 75,528. The predictor decides whether the order of the classes, the high bits of the first code bytes, carries value.

Under v12 on the first 4,000,000 bytes, the same text in both:

| list | first tree | the best, chain to the last 2 and P5 |
|---|---|---|
| english.dic | 1,506,658 | 1,470,804 |
| english.dic's classes scattered (F6f) | 1,514,480 | 1,478,380 |

Settles: measured on the slice. The scatter costs 7,576 bytes, 0.52%, near four times any order inside the classes. The order of the classes carries value for the predictor. An order of the classes by likeness may take more off than english.dic's.

### F6g and F6h: english.dic's classes in the order of the split, through kcr on enwik8

`CLS_CLASS_SPLIT` in `dic_class.c` orders english.dic's whole classes of 80 by the same split into halves, along the bits of their code bytes. Each class is one item. Its neighbors are its row and its column of the matrix of class pairs, from exact pair counts over a window of 6 words.

Tier 2 has 48 classes, keyed 0xD0 + k. The first split is therefore 0xD0 to 0xDF against 0xE0 to 0xFF. Tier 3 has 507 full classes, keyed (0xF0 + j / 32, 0xD0 + j mod 32), and the bits of the group split first. The short last class of 35 words stays at the end, and no class leaves its run of 80 places. The words are the same.

F6g puts the classes in that order on F6e, and F6h on english.dic's own order inside each class. Each text is 52,441,626 bytes: `f6g_text_engsplit2.x`, sha256 `366afa09…a27294fa`, list `f6g_engsplit2.dic`, sha256 `65e63fb1…ff9251c1`; `f6h_text_engclasssplit.x`, sha256 `3aa480ae…a1a3645e`, list `f6h_engclasssplit.dic`, sha256 `7778faa4…117e0450`.

| list | every stream | text | list |
|---|---|---|---|
| english.dic | 24,084,206 | 23,059,625 | 153,232 |
| F6e, the split inside each class | 23,993,844 | 22,963,058 | 159,928 |
| F6g, F6e and the split of the classes | 23,994,969 | 22,964,528 | 159,687 |
| F6h, the split of the classes, english.dic's order inside | 23,938,564 | 22,907,861 | 160,297 |

Settles: measured through kcr, for the record; the predictor decides it.

Under v12 on the first 4,000,000 bytes, the same text in each:

| order of the classes | order inside a class: english.dic's | order inside a class: the split's |
|---|---|---|
| english.dic's | english.dic, 1,470,804 | F6e, 1,468,836 |
| the split's | F6h, 1,471,436 | F6g, **1,468,400** |
| scattered (F6f) | 1,478,380 | |

Settles: measured on the slice. The split of the classes takes 436 off on the split's order inside them, for F6g, 2,404 under english.dic and the best list measured. On english.dic's order inside them it costs 632. The two levels of order interact. The split of the classes is worth less than a scatter costs. The order of english.dic's classes holds most of what an order of them can give.

Under v29, the best predictor at that point, F6e's gain mostly holds:

| list | chain to the last 2, and P5 | mean of P12 by the order, the last byte and the match | P10's coded bytes |
|---|---|---|---|
| english.dic | 1,461,213 | 1,453,145 | 1,461,734 |
| F6e | 1,459,669 | **1,451,516** | 1,460,185 |

Settles: measured on the slice. F6e takes 1,629 off under v29, against 1,968 under v12: P12 takes a sixth of a list's gain, and the rest holds.

### F6i: F6g and the split of tier 1

F6g with the same split on tier 1, the 80 words of one byte, keyed 0x80 + k. Each word is its own class, with its vector from exact pair counts. Tiers 2 and 3 are byte for byte F6g's, and the words are the same. The text is `f6i_text_engsplit3.x`, sha256 `87541aaf…f47cd30b`, 52,441,626 bytes, and its list `f6i_engsplit3.dic`, sha256 `6fd70e05…69acc3b7`. Under v12 on the first 4,000,000 bytes against F6g's 1,468,400, it measures the split of tier 1 alone.

| list | every stream | text | list | text before kcr |
|---|---|---|---|---|
| F6i | 23,987,390 | 22,956,828 | 159,821 | 52,441,626 |

Under v12 on the first 4,000,000 bytes, the same text in both:

| list | first tree | the best, chain to the last 2 and P5 |
|---|---|---|
| F6g | 1,504,248 | **1,468,400** |
| F6i, F6g and the split of tier 1 | 1,504,344 | 1,468,579 |

Settles: refuted on the slice, 179 bytes worse: english.dic's order of tier 1 stays. The list is F6g's, and the work on the order of the list ends here.

### F9: the steps together, on fx2-cmix's page order

The steps run on the page order of `f7_text_fx.x`. They are the split, F8b's entities before the bracket runs, the bracket runs, F6g's list and one escape for each UTF-8 character. The entities take both the named and the numeric kinds. Each step comes back byte for byte. The text is `f9_text_combined.x`, sha256 `d1a3b9c8…cf08c88c`, 52,187,571 bytes in 860,363 lines, as many as `f7_text_fx.x`; the table `f9_ents.tab` is 105 bytes, sha256 `fd4f882f…b833e470`, and the list `f9_list.dic`, sha256 `65e63fb1…ff9251c1`, is F6g's.

| text | text through kcr |
|---|---|
| `f7_text_fx.x`, english.dic on fx2-cmix's order | 22,153,370 |
| F9 | 22,060,554 |

Settles: measured through kcr, for the record: the steps together take 92,816 off the text. The predictor decides whether the gains add. It runs v34 with P9's warm-up, each text cut at its first 66,149 lines and warmed by its own list. The cuts are 3,999,893 bytes of `f7_text_fx.x` and 3,989,991 of F9.

Each cost is that of the list and the cut together, less that of the list alone:

| what | `f7_text_fx.x`, english.dic | F9, F6g's list | F9 against it |
|---|---|---|---|
| first tree | 1,452,449 | 1,450,632 | −1,817 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,407,824 | 1,406,064 | −1,760 |
| mean of the 6 P12 steps | 1,399,524 | **1,397,749** | −1,775 |
| P10's coded bytes | 1,408,379 | 1,406,540 | −1,839 |

Settles: measured on the slice. The steps together take 1,775 bytes off under v34 with the warm-up, 0.13%. That is less than the sum of their gains one by one under v12, F8b's 839 and F6g's 2,404. The gains partly overlap, and the correction steps take part of each. The two cuts begin with other pages than english.dic's slice in id order. Their sizes therefore do not compare with it.

### F6a, F6c and F6d under the predictor: grouping against order

v12 on the first 4,000,000 bytes of each text. All four lists have codes of the same lengths, and each cut therefore holds the same text.

| grouping | order inside a class by count | order inside a class by likeness | likeness against count |
|---|---|---|---|
| the class list's | F6a, 1,474,045 | F6c, 1,472,142 | −1,903 |
| english.dic's | F6d, 1,471,828 | english.dic, **1,470,804** | −1,024 |
| english.dic's against the class list's | −2,217 | −1,338 | |

Settles: measured on the slice. Under the predictor both of english.dic's choices win: its grouping, by 2,217 and 1,338 bytes, and the order of like words side by side, by 1,024 and 1,903. Under kcr each turns the other way, and by about 50 times as much on all of enwik8. Each effect under the predictor is near 0.1% of the slice, and english.dic as it stands is the best list measured.

### F8: entities to single bytes, through kcr on enwik8

What phda9's chain of `hent` steps does (`readalike_prepr/phda9_preprocess.h`). It turns XML escapes to bytes, swaps runs of 1 and 2 of `[ ] { } &`, and sends the language links to their own stream. The front end here already does each of these, but for `&` in the swap. The chain also does two steps that the front end does not. `hent2` turns a fixed list of 8 named entities to one byte after `&`. `hent5` turns `&#N;` with N over 255 to an escape and UTF-8.

`ents.c` counts the named entities of the text and gives the 25 most used one free control byte each. No such byte is one of fx2-cmix's marks 6, 7 and 12, nor 5, tab or newline. The 25 names ship as a 105-byte table.

With `numeric`, `&#N;` with no leading zero and N over 127 becomes 0x01 and the UTF-8 of N. The step sits before the bracket runs and english.dic, and every step comes back byte for byte. enwik8 holds 175 names in 34,930 uses. The 25 take 31,620 uses, and the other 3,310 uses are 21,505 bytes. The named stream is `f8_text_ents.x`, sha256 `5992483c…4659344a`, and its table `f8_ents.tab`, sha256 `fd4f882f…b833e470`.

| way | every stream | text | table | text before kcr |
|---|---|---|---|---|
| none (F6, english.dic) | 24,084,206 | 23,059,625 | 0 | 52,441,626 |
| named, the 25 | **24,070,138** | 23,045,452 | 105 | 52,344,922 |
| named and numeric | 24,070,989 | 23,046,303 | 105 | 52,335,225 |

Settles: measured through kcr. The 25 named entities take 14,068 bytes off every stream and 96,704 off the text before kcr. Under kcr, numeric entities lose 851. The escape of fx2-cmix of each byte from 0x80 up with 0x0C makes a character of 3 bytes cost 7, as most `&#NNNN;` forms do.

### F8b: one escape for each UTF-8 character, through kcr on enwik8

fx2-cmix's word coder (`Dictionary::Encode`) puts 0x0C before each byte from 0x80 up. A UTF-8 character therefore costs twice its length. With `FX2_UTF8=1`, `fx2dict.c` escapes the lead byte alone, and the continuation bytes go plain. The way back reads their count from the lead. A lead without its whole character is a refusal, and enwik8's text has none.

That text holds 110,029 leads and 133,920 continuation bytes after the bracket runs. The output of the plain build does not change, byte for byte, and every row comes back byte for byte. The F8 rows count the 105-byte table. The best row is `f8b_text_ents_utf8.x`, sha256 `9d7f1d06…38124814`.

| way, english.dic, id order | every stream | text | text before kcr |
|---|---|---|---|
| F6 | 24,084,206 | 23,059,625 | 52,441,626 |
| F6 and UTF-8 | 24,075,754 | 23,051,173 | 52,307,706 |
| F8 named | 24,070,138 | 23,045,452 | 52,344,922 |
| F8 named and UTF-8 | 24,059,419 | 23,034,733 | 52,211,002 |
| F8 named and numeric | 24,070,989 | 23,046,303 | 52,335,225 |
| F8 named, numeric and UTF-8 | **24,057,826** | 23,033,140 | 52,187,571 |

Settles: measured through kcr. One escape a character takes 8,452 bytes off F6 alone. With it, numeric entities turn from a loss of 851 to a gain of 1,593 against named and UTF-8: their cost was the double escape. The best takes 26,380 off F6. The titles and the comments keep the old escape.

### F8 and F8b under the predictor

v12 on the first 64,254 lines of each text, the same text in each.

| text | bytes | first tree | the best, chain to the last 2 and P5 | against F6 |
|---|---|---|---|---|
| F6, english.dic | 3,999,994 | 1,506,657 | 1,470,803 | |
| F8, the 25 named entities | 3,992,910 | 1,506,588 | 1,470,619 | −184 |
| F8b, named, numeric and one escape a character | 3,983,082 | 1,505,880 | **1,469,964** | −839 |

Settles: measured on the slice. Both gains hold under the predictor, smaller than under kcr: −839 on these 4,000,000 bytes, against −26,380 under kcr on all of enwik8.

### F7a: page order from the word web, through kcr on enwik8

`includes/instrument/word_web/word_web_corpus.c`, linked unchanged. Each page is one row, and its title is the form. Its link targets, categories among them, case folded and `_` as space, are its concept keys. A key that more than a cap of pages share joins none.

The walk starts at page 0. Each step goes to the unplaced page of the largest concept edge to the page placed last, the least page on a tie. Where no such page remains, it goes to the least unplaced page. The decoder sorts by id, and nothing ships. Then the front end of F6 and F7.

| order | every stream | text | id stream |
|---|---|---|---|
| ids (F6) | 24,084,206 | 23,059,625 | 1,901 |
| rc | 23,774,151 | 22,745,679 | 17,756 |
| word web, keys in at most 64 pages (408,893 keys, 1,580,696 edges, 3,163 jumps) | 23,469,587 | 22,417,820 | 20,392 |
| word web, keys in at most 256 pages (3,014 jumps) | 23,459,451 | 22,415,998 | 20,597 |
| fx2-cmix's list | 23,158,954 | 22,153,370 | 16,715 |

| what | bytes | settles |
|---|---|---|
| fx2-cmix's list on its own, raw / kcr / xz -9e | 1,094,862 / 326,488 / 306,412 | the list ships in the decompressor for enwik9 |

Settles: measured. The word web at 256 takes 624,755 bytes off ids and 314,700 off rc; at 64, 614,619 and 304,564. The cap moves the sum by 10,136 bytes. The list of fx2-cmix beats the word web by 300,497 (at 256) and 310,633 (at 64) on enwik8. That is about its own coded size, 326,488 under kcr. On enwik9 both orders gain more, and the comparison waits on the enwik9 run.

Further steps of the walk, each row with every change of the rows above it; every order comes back byte for byte:

| order | every stream | text | id stream |
|---|---|---|---|
| word web, link keys, cap 256, greedy | 23,459,451 | 22,415,998 | 20,597 |
| and each page's own title as a key | 23,450,371 | 22,408,481 | 20,634 |
| and a step back at a dead end (jumps 2,929 → 365) | 23,451,850 | 22,405,572 | 23,726 |
| and redirects last in id order | 23,445,571 | 22,405,622 | 19,038 |
| and words of the text as keys, in 2 to 16 pages | 23,412,839 | 22,374,098 | 18,956 |
| words in 2 to 64 pages | 23,369,289 | 22,336,912 | 19,014 |
| words in 2 to 256 pages | 23,352,390 | 22,320,294 | 19,216 |
| words in 2 to 64 pages, the next page by key share, shared / (keys a + keys b − shared), by integer cross products | 23,337,060 | 22,305,637 | 18,975 |
| words in 2 to 256 pages, by key share | **23,280,464** | 22,251,185 | 19,144 |
| fx2-cmix's list, not counted | 23,158,954 | 22,153,370 | 16,715 |

Settles: measured. The measure refutes the step back alone, +1,479 bytes. Words as keys, picked by key share, are the lever: 71,926 bytes at cap 256. The best is 121,510 bytes above fx2-cmix's list, which is 326,488 bytes under kcr on its own.

A word key is byte 1, then a run of 3 or more letters, case folded. At cap 256 the web holds 2,159,080 keys and 17,845,060 edges, in 65 s and 2.7 GB on enwik8. Edges grow with the square of each key's pages, and enwik9 therefore needs a sparse web.

### F7 and F7a under the predictor, on the whole text stream of enwik8

v12 over each whole text stream, english.dic's codes, 52,441,626 bytes each.

| page order | first tree | the best, chain to the last 2 and P5 | through kcr | time |
|---|---|---|---|---|
| id order, `f6_text_elu.x` | 18,328,377 | 18,008,692 | 23,059,625 | 5,328 s |
| fx2-cmix's list, `f7_text_fx.x` | 17,590,624 | **17,278,118** | 22,153,370 | 5,373 s |
| the word web at cap 256, `f7a_text_web.x` | 17,878,274 | 17,566,767 | 22,251,185 | 4,686 s |
| F7d, the web split into halves, `f7d_text_websplit32.x` | 17,600,088 | 17,289,599 | 22,158,640 | 5,227 s |
| F7e, every ranked pair tried, `f7e_text_websplitscan.x` | 17,604,467 | 17,293,967 | 22,152,106 | 5,263 s |

Settles: measured. Under the predictor fx2-cmix's list takes 730,574 bytes off id order, 4.1%, and the word web 441,925. The list beats the web by 288,649 bytes, three times its lead under kcr. The predictor's gain over kcr is 22% to 25% on each order. Each run shared the machine with four to six others.

The list of fx2-cmix comes from text embeddings of a neural model, which t-SNE reduces to one coordinate (`src/article_order/*.ipynb`). Under R1 it is therefore a mark to measure against and not a page order to ship. F9 on that order is a mark too.

### F7b: the word web split into halves, through kcr on enwik8

The order of fx2-cmix has three layers. The first is the t-SNE coordinate, the neural part. The second is k-means on it into groups of about 80, the groups in the coordinate's order and id order inside each. The third is the rules of `manual-sort.ipynb`, a stable sort that sends five kinds of page to the end in blocks. The kinds are census stubs, `Image:` pages, disambiguation pages, `{{geodis}}` and `{{hndis` pages, `hndis` last, with the redirects after all. The last two are rules, tried here on the word web.

`WEB_SPLIT` in `web_order.c` splits the walk's order of the pages that are not redirects at its middle. The halves trade pages in pairs while a trade raises the likelihood of their key counts as two multinomials. The counts are links, own title, and words in 2 to 256 pages, by exact integer x log2 x. Each half splits again, down to single pages. The text of F7b with the rule blocks is `f7b_text_websplit.x`, sha256 `ff87e906…12bd2a04`, 52,441,626 bytes.

| order | every stream | text |
|---|---|---|
| fx2-cmix's list, the mark | 23,158,954 | 22,153,370 |
| the word web at cap 256 (F7a) | 23,280,464 | 22,251,185 |
| F7a, groups of 80 with id order inside | 23,732,411 | 22,705,024 |
| F7a and the rule blocks | 23,278,861 | 22,249,463 |
| F7b, the web split into halves | 23,230,660 | 22,213,624 |
| F7b and the rule blocks | **23,223,802** | 22,207,374 |

Settles: measured through kcr. On the walk, groups of 80 lose 451,947: they need the smooth coordinate. The split and the rule blocks take the gap to fx2-cmix's list from 121,510 to 64,848. The predictor decides it, against the whole-stream rows above.

A cut of the first 4,000,000 bytes does not judge an order. Two orders put other pages first, and the cut then compares other text. Only the whole stream is fair.

**F7c** turns the second half of a range end for end, once both halves are in order (`WEB_SPLIT 2`). It turns the half where its last page shares more keys with the first half's last page than its first page does. Every stream is 23,222,143 bytes and the text 22,206,794, 1,659 under F7b with the rule blocks. Settles: measured through kcr; too small for a whole-stream run of its own, and it goes into the next order.

**F7d** is F7c with up to 32 rounds of trades a split in place of 8; a round ends early when no trade gains. The text is `f7d_text_websplit32.x`, sha256 `5f8343c9…043bfbd0`, 52,441,626 bytes. The order takes 83 s and 2.7 GB on enwik8.

| order | every stream | text |
|---|---|---|
| fx2-cmix's list, the mark | 23,158,954 | 22,153,370 |
| F7b, 8 rounds | 23,223,802 | 22,207,374 |
| F7c, the seam turned | 23,222,143 | 22,206,794 |
| F7d, 32 rounds | **23,174,074** | 22,158,640 |
| 128 rounds | 23,179,490 | 22,163,515 |

Settles: measured through kcr. 32 rounds take the gap to fx2-cmix's list to 15,120 in every stream and 5,270 in the text; the trades settle by 32 rounds, and 128 are no better. Under v12 on the whole text stream F7d is 17,289,599 bytes: 277,168 under the word web, and 11,481 over fx2-cmix's list, 0.07%. The order kcr gives carries over to the predictor, with each gap about twice as wide.

**F7e** is F7d with a round that tries every ranked pair, where F7d's stops at the first pair that does not gain (`WEB_SPLIT_SCAN`). The text is `f7e_text_websplitscan.x`, sha256 `55ee8b84…34250e75`, 52,441,626 bytes. The order takes 64 s and 2.7 GB on enwik8.

| order | every stream | text | id stream |
|---|---|---|---|
| fx2-cmix's list, the mark | 23,158,954 | 22,153,370 | |
| F7d | 23,174,074 | 22,158,640 | |
| F7e | 23,165,888 | **22,152,106** | 19,710 |

Settles: measured through kcr. F7e's text codes 1,264 under fx2-cmix's list, the first order from counts to pass it. Every stream is still 6,934 over, most of it in the id stream. Under v12 on the whole text stream F7e is 17,293,967 bytes: 4,368 over F7d and 15,849 over fx2-cmix's list, where kcr put its text 6,534 under F7d.

The predictor refutes it. The coder kcr ranks orders that differ by tens of thousands of bytes as the predictor does. It does not rank orders that differ by a few thousand the same way.

The tree of joint count tables alone, before any APM, P5 or P12, ranks the five orders as the best of v12 does. The gaps are about the same. F7d is 9,464 over fx2-cmix's list where the best is 11,481, and F7e 13,843 where it is 15,849. F7e is 4,379 over F7d where the best is 4,368. The order's effect lives in the counts of the contexts. A model of counts alone can therefore judge an order in place of kcr.

### The judge: a model of counts that ranks page orders

`judge.c` codes a whole text stream in 58 s and 780 MB. Its contexts are the hashed orders 1 to 6, the word and the word pair, in groups of 16 slots a nibble with a check. Each slot holds a chance and a count; the count sets the step, 1/(n + 1.5) with n at most 255. The orders join in stretch by fixed weights, (count + 1) × (order + 1), and the judge learns no weight. The cost is an exact integer log2.

| order | judge | over fx2-cmix's list, judge | over fx2-cmix's list, v12 |
|---|---|---|---|
| fx2-cmix's list, the mark | 28,776,572 | 0 | 0 |
| F7d | 28,792,239 | 15,667 | 11,481 |
| F7e | 28,796,086 | 19,514 | 15,849 |
| the word web | 29,134,371 | 357,799 | 288,649 |
| id order | 29,599,231 | 822,659 | 730,574 |
| F7d and links in up to 512 pages, no scan | 28,804,740 | 28,168 | |
| F7f, the scan and links in up to 512 pages | 28,755,478 | −21,094 | |

Settles: measured. The judge ranks the five orders as v12 does, F7e over F7d by 3,847 where v12 has 4,368, each gap 1.1 to 1.4 times v12's. The cap of 512 alone is 12,501 over F7d by the judge, and refuted there. F7f is the first order outside the cases that set the judge; its v12 run checks it. The judge read the same files as those on S: F7e `55ee8b84…`, F7f `f3d3e87a…`.

The scan alone and the cap alone each cost, yet the two together take 36,761 off F7d. The trades of the split follow a path. A small change of keys or of a trial's rule can therefore move the order. The move can be tens of thousands of the judge's bytes, either way. An order counts as a gain only past the spread of orders that differ by a pass or two.

**F7e from id order** (`WEB_NO_WALK`) starts the splits from id order in place of the walk: 23,175,590 bytes in every stream, text 22,162,297. Settles: refuted through kcr, 9,702 over F7e; the walk is the better start.

### F10: the id stream as a permutation, through kcr on enwik8

The id stream holds signed steps. A page order makes the ids a permutation of the sorted list, and the steps pay for both at once. `idrank.c` writes the sorted list as steps, then each page's rank among the ids not yet seen.

Way 2 writes the ranks before the closing run of zero ranks as one number of mixed radix. That closing run is the redirects, which come last in id order. Each digit's radix is the count of ids not yet seen, and that is exact where the order has no likeness to the ids. It gives back each byte.

| id stream | steps | ranks | change of rank | way 2 |
|---|---|---|---|---|
| F7e | 19,710 | 19,066 | 18,782 | **15,899** |
| fx2-cmix's list | 16,715 | 18,985 | 15,826 | 15,895 |

Settles: measured through kcr. Way 2 is 1,915 bytes of gaps under kcr and the number raw, 13,984 for F7e. Under kcr the number costs 1,265 more, and it therefore goes in a stored block. With way 2 on both, F7e is 3,943 over fx2-cmix's list in every stream; the links stream holds 4,150 of it, and F7e's text is still 1,264 under. It is a side stream and does not touch the text runs.

### The caps on the keys of F7e, and three other splits, through kcr on enwik8

Every stream has the rule blocks. A cap is the most pages a key may be in, for links and for words.

| caps, links and words | every stream | text |
|---|---|---|
| 256, 256 (F7e) | 23,165,888 | 22,152,106 |
| 512, 256 (F7f) | **23,162,367** | 22,150,729 |
| 1,024, 256 | 23,177,460 | 22,162,204 |
| 2,048, 256 | 23,174,098 | 22,161,680 |
| 512, 128 | 23,175,805 | 22,162,167 |
| 512, 512 | 23,164,929 | 22,152,773 |

Against F7f, each refuted:

| split | every stream, against F7f |
|---|---|
| each key counted at each time it occurs, not once a page | +283,011 |
| the cost of recursive graph bisection (Dhulipala et al. 2016, d log2(n/(d+1)), no totals of the halves) | +140,466 |
| a start from the second eigenvector of the page and key likeness over degree, by integer power steps (300 steps, scale 2^40) | +13,315 |
| that eigenvector alone, with no split | +910,406 |

Settles: measured through kcr. F7f's text is 2,641 under fx2-cmix's list. The multinomial with the totals of the halves beats the bisection cost; the eigenvector sets a few pages apart and leaves the rest near 0. F7f goes to the predictor once F7d and F7e show that the order kcr gives carries over to it. Its text is `f7f_text_links512.x`, sha256 `f3d3e87a…da50c3cd`, 52,441,626 bytes. Its order has links in up to 512 pages, words in up to 256, 32 rounds, every ranked pair tried, the seam turned, and the rule blocks.

### P1 to P5 on the slice of the article text

The sample: the first 4,000,000 bytes of the article text of enwik8 after split, the word list by savings and the bracket runs, in id order (`elu.text.wr`). Each size is Σ −log₂ p / 8 (H0). The program is `build/hutter/experiments/predictor_experiments.c`, integers only. Each model's slot is a counter of a 22-bit chance and a count to 255, moved by 1/(n + 1.5). References on the same bytes: xz -9e 1,878,080; kcr 1,909,549, every block back byte for byte.

| what | first run: 12 tables of 2^22 slots, no check | second run: an 8-bit check per slot, a miss clears the slot; a tree level for a context that has seen no bit |
|---|---|---|
| P1 order 0 | 2,919,794 | 2,919,794 |
| P1 order 1 | 2,305,987 | 2,304,961 |
| P1 order 2 | 2,080,489 | 2,068,429 |
| P1 order 3 | 2,327,474 | 2,212,701 |
| P1 order 4 | 3,012,536 | 2,670,390 |
| P1 order 5 | 3,605,940 | 3,063,896 |
| P1 order 6 | 3,988,134 | 3,366,421 |
| P1 order 8 | 4,330,666 | 3,658,539 |
| P1 word | 2,584,797 | 2,560,981 |
| P1 word pair | 3,286,218 | 2,989,906 |
| P1 column and the byte above | 2,955,882 | 2,957,611 |
| P1 bytes 2 and 3 back | 2,506,769 | 2,494,565 |
| P1 match, 6 bytes | 3,314,728 | 3,314,728 |
| P2 back-off, k = 1 / 2 / 4 / 8 | 4,330,617 / 4,077,546 / 3,585,426 / 2,877,030 | 2,107,085 / 1,975,675 / 1,939,135 / 1,954,014 |
| P2 the same, then APMs by order chosen and by match length | 2,794,284 / 2,741,519 / 2,614,015 / 2,363,341 | 1,883,650 / 1,854,775 / 1,869,056 / 1,905,874 |
| P3 tree of joint count tables, keyed by the byte so far | 1,770,968 | **1,715,782** |
| P4 least cost, decay 1/16, by bit place / by byte so far | 2,179,722 / 2,101,120 | 2,132,054 / 2,028,291 |
| P4 least cost, decay 1/64, by bit place / by byte so far | 2,100,712 / 2,036,237 | 2,077,143 / 1,996,916 |
| P5 2^−cost, decay 1/16, by byte so far, in chances / in stretch | 1,991,075 / 1,880,584 | 1,971,933 / 1,842,887 |
| P5 2^−cost, decay 1/64, by byte so far, in chances / in stretch | 1,957,114 / 1,928,940 | 1,922,208 / 1,883,877 |
| P5 2^−cost, by bit place, decay 1/16 and 1/64, in chances / in stretch | 2,079,149 / 1,929,258; 2,024,507 / 1,980,026 | 2,072,389 / 1,900,614; 2,004,682 / 1,947,807 |

Settles: measured. The tree of joint count tables (P3) is the least: 1,715,782 bytes, 162,298 under xz -9e and 193,767 under kcr. A check per slot takes 55,186 bytes off it and 852,470 off the back-off at k = 2 with no APM. A slot that another context filled then no longer reads as seen. Weights of 2^−cost in stretch beat least cost at every setting, and in chances they lose to stretch at every setting. The tree refutes the back-off alone; with APMs the back-off comes within 139,000 bytes of the tree.

### P3 keyed by order, and the counter rules, on two slices

A second sample: the first 4,000,000 bytes of the article text after split, bracket runs and english.dic, in id order (`f6_text_elu.x`, sha256 `9d07cd94…be42706`). References on it: xz -9e 1,783,344; kcr 1,766,466, every block back byte for byte.

Each counter of the program (the model slots, the tree's cells and the APMs' bins) runs under three rules. **Adaptive** moves a chance by 1/(n + 1.5) with n up to 255. **Laplace** is (k + 1) / (n + 2) over exact counts, the rule of `exact_counts.h`. **KT** is (k + ½) / (n + 1) over the same counts. Exact counts halve at n = 65,535. P5 also runs with no decay: each model's whole cost so far, weighted by 2^−(its cost over the least), in integers.

| what | text by savings: adaptive / Laplace / KT | text by english.dic: adaptive / Laplace / KT |
|---|---|---|
| P1 order 2, the best model alone | 2,068,429 / 2,116,676 / 2,089,425 | 1,925,146 / 1,967,355 / 1,946,952 |
| P1 column and the byte above | 2,957,611 / 2,932,661 / 2,940,448 | 3,050,360 / 3,026,109 / 3,033,783 |
| P2 back-off k = 2, APMs | 1,854,775 / 1,876,052 / 1,856,860 | 1,737,760 / 1,756,671 / 1,738,521 |
| P3 tree keyed by the byte so far | **1,715,782** / 1,727,823 / 1,719,599 | 1,589,932 / 1,606,881 / 1,598,929 |
| P3 tree keyed by the byte so far and the longest order seen at 2 bits | 1,747,250 / 1,763,746 / 1,748,229 | 1,624,002 / 1,644,470 / 1,629,225 |
| the same, then APMs by order and by match length, mean in stretch | 1,739,953 / 1,754,546 / 1,742,095 | 1,616,583 / 1,634,324 / 1,622,568 |
| that, and P5 decay 1/16 by byte so far in stretch, mean in stretch | 1,716,686 / 1,758,607 / 1,736,764 | **1,588,226** / 1,629,486 / 1,610,303 |
| P4 least cost, decay 1/16 / 1/64 / none, by byte so far | 2,028,291 / 1,996,916 / 1,999,887 (adaptive) | 1,875,628 / 1,845,635 / 1,848,224 (adaptive) |
| P5 2^−cost in stretch, decay 1/16, by byte so far | 1,842,887 / 1,937,400 / 1,889,203 | 1,694,596 / 1,778,847 / 1,738,771 |
| P5 2^−cost in stretch, decay 1/64, by byte so far | 1,883,877 / 1,939,570 / 1,906,942 | 1,735,769 / 1,783,913 / 1,758,060 |
| P5 2^−cost in stretch, no decay, by byte so far | 1,984,799 / 2,014,728 / 1,993,923 | 1,833,750 / 1,857,499 / 1,841,855 |

Settles: measured.
- The adaptive counter beats Laplace and KT at every combiner on both samples, by 0.5% to 5%. KT beats Laplace everywhere. The measure refutes exact counts of the whole past as the counter of this predictor: the text moves, and a counter that forgets follows it. They win only on the column model, by under 1%.
- Decay 1/16 refutes P5 with no decay: a mixture over the whole past sticks to the model that led early.
- The measure refutes the tree keyed by the longest order seen as well as by the byte so far. It is 31,468 bytes worse on the first sample, since more keys thin each cell's counts.
- english.dic's text codes 125,850 bytes smaller than the text by savings under the tree (1,589,932 against 1,715,782): F6 holds under the predictor too.
- On english.dic's text the best is 1,588,226 bytes: 195,118 under xz -9e and 178,240 under kcr.

### What the hash collisions cost, on the two slices

The same program, adaptive counter, with 2^24 slots a hashed model in place of 2^22. Each slot keeps its 8-bit check. The difference is what collisions cost at 2^22 slots on 4,000,000 bytes.

| what | text by savings: 2^22 / 2^24 / change | text by english.dic: 2^22 / 2^24 / change |
|---|---|---|
| P1 order 2 | 2,068,429 / 2,054,884 / −13,545 | 1,925,146 / 1,914,822 / −10,324 |
| P1 order 4 | 2,670,390 / 2,517,608 / −152,782 | 2,515,250 / 2,357,770 / −157,480 |
| P1 order 5 | 3,063,896 / 2,908,177 / −155,719 | 2,954,702 / 2,786,942 / −167,760 |
| P1 word pair | 2,989,906 / 2,902,964 / −86,942 | 2,930,340 / 2,834,164 / −96,176 |
| P2 back-off k = 2, APMs | 1,854,775 / 1,836,953 / −17,822 | 1,737,760 / 1,723,973 / −13,787 |
| P3 tree | 1,715,782 / 1,707,542 / −8,240 | 1,589,932 / 1,583,978 / −5,954 |
| P3 with APMs and P5, mean in stretch | 1,716,686 / **1,703,765** / −12,921 | 1,588,226 / **1,578,364** / −9,862 |
| P5 2^−cost in stretch, decay 1/16, by byte so far | 1,842,887 / 1,819,734 / −23,153 | 1,694,596 / 1,676,282 / −18,314 |

Settles: measured. Alone, the orders 4 and 5 lose about 150,000 bytes each to collisions at 2^22 slots. The combiners lose 6,000 to 23,000, under 1.5%: a model that lost its slot has few counts, and the tree and the back-off then read the shorter orders. The best is now 1,578,364 bytes on english.dic's text, 204,980 under xz -9e and 188,102 under kcr. The text of enwik9 is about 250 times the slice. The tables of R3 and exact counts of contexts (the sift) are therefore a question for the full text and not for the slice.

### Bit histories, the word triple, and the APM by place in the word, on the two slices

2^24 slots, the adaptive counter. Three additions at once:
- Each slot keeps a bit history beside its counter: its count of 0s and of 1s, each at most 15, and its last bit. A bit raises its own count, and drops the other count, where it is over 2, to half plus 1. A state map of adaptive counters per model, one for each of the 1,024 states, gives the history's chance. This is the indirect model of fxcm and of lpaq, as counts and states only. The tree's first level pairs each model's counter with its history.
- A hashed model of the word triple.
- An APM keyed by the place in the word and the byte so far, third in P2's chain and after the tree. The place is the letters of the word so far, at most 15.

| what | text by savings | text by english.dic |
|---|---|---|
| P1 order 2: counter / bit history | 2,054,884 / 2,013,956 | 1,914,822 / 1,856,605 |
| P1 order 4: counter / bit history | 2,517,608 / 2,441,638 | 2,357,770 / 2,296,564 |
| P1 word pair: counter / bit history | 2,902,964 / 2,841,919 | 2,834,164 / 2,757,919 |
| P1 word triple: counter / bit history | 3,524,588 / 3,356,110 | 3,494,060 / 3,380,249 |
| P2 back-off k = 2, three APMs | 1,814,011 | 1,697,489 |
| P3 tree, 27 inputs | 1,655,243 | 1,521,862 |
| P3 tree, then the APM by place in the word, mean in stretch | 1,650,173 | 1,517,456 |
| P3 tree, then APMs by order, match length and place in the word, mean in stretch | 1,647,116 | 1,515,413 |
| that, and P5 decay 1/16 by byte so far in stretch, mean in stretch | **1,637,881** | **1,504,435** |
| P5 2^−cost in stretch, decay 1/16, by byte so far | 1,765,218 | 1,613,333 |

Settles: measured. The bit history beats the counter at every order from 1 up, by 2% to 5% alone. The tree falls by 52,299 and 62,116 bytes against 2^24 slots without these additions; the run does not part the history's share from the triple's. The APM by place in the word takes 5,070 and 4,406 off the tree. The best on english.dic's text is 1,504,435 bytes: 278,909 under xz -9e and 262,031 under kcr. The run takes 334 s on 4,000,000 bytes, twice the run before.

### APMs by the last byte and the last 2 bytes, on the two slices

The run before, with two APMs more at the end of the tree's chain. The first takes the last byte and the byte so far as its key. The second takes 12 bits of a hash of the last 2 bytes and the byte so far. Each output is a fixed mean in stretch.

| what | text by savings | text by english.dic |
|---|---|---|
| tree, chain by order, match length and place in the word, mean with the tree | 1,647,116 | 1,515,413 |
| that chain, then the APM by the last byte, mean with the tree | 1,639,606 | 1,507,501 |
| that chain, then the APMs by the last byte and the last 2, mean with the tree | 1,644,978 | 1,512,313 |
| the same, ¼ tree and ¾ chain | 1,677,808 | 1,541,457 |
| chain to the last 2, and P5, mean | 1,624,249 | 1,492,832 |
| chain to the last 2, and P5, ⅔ and ⅓ | **1,619,584** | **1,488,681** |

Settles: measured. The APM by the last byte takes 7,912 bytes off the chain on english.dic's text. The APM by the last 2 bytes after it gives back 4,812: its 1,048,576 sets are too thin on 4,000,000 bytes. The measure refutes more weight on the chain. The best is 1,488,681 bytes on english.dic's text, 294,663 under xz -9e and 277,785 under kcr, in 389 s.

### A second tree, and the skip word and the bracket, on english.dic's slice

From here each run is on english.dic's slice alone. Two runs, each on the one before:
- **v7.** A second tree takes the table space of the tree keyed by order, which the measure refuted. It pairs the counters with each other and the histories with each other, and its key is the byte so far. The APM chain then runs on the mean of the two trees in stretch.
- **v8.** Two hashed models more, each with its bit history. One is the word with the word 2 back, and one the word with its innermost open bracket and the depth. The stack holds 16 brackets of `[ { ( <`; english.dic's text holds `[` and `(` only, as fx2-cmix's swap moves `{` and `<`.

| what | v6 | v7 | v8 |
|---|---|---|---|
| P1 the word with the word 2 back: counter / bit history | | | 3,146,008 / 3,064,559 |
| P1 the word in its bracket: counter / bit history | | | 2,474,311 / 2,387,567 |
| first tree | 1,521,862 | 1,521,862 | 1,515,578 |
| second tree | | 1,517,850 | 1,511,245 |
| mean of the two trees | | 1,497,884 | 1,490,878 |
| chain by order, match length and place in the word, mean with the trees | 1,515,413 | 1,493,998 | 1,486,282 |
| that chain, then the APM by the last byte, mean | 1,507,501 | 1,488,259 | 1,481,069 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,488,681 | 1,479,212 | **1,473,324** |

Settles: measured. The second tree alone beats the first by 4,012 bytes, and their fixed mean takes 23,978 off the first. The new contexts take 5,888 off the best. The best is 1,473,324 bytes: 310,020 under xz -9e and 293,142 under kcr, in 393 s.

### The last 2 bits in each history, and APMs that move both bins, on english.dic's slice

Each run is against v8, with one change each. The run **v9** keeps the last 2 bits in each bit history, 2,048 states a model. The run **v10** moves both of an APM's two nearest bins in place of the nearer one alone.

| what | v8 | v9 | v10 |
|---|---|---|---|
| mean of the two trees | 1,490,878 | 1,491,304 | 1,490,878 |
| chain by order, match length and place in the word | 1,486,282 | 1,486,666 | 1,486,479 |
| that chain, then the APM by the last byte | 1,481,069 | 1,481,414 | 1,480,116 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,473,324 | 1,473,596 | **1,472,960** |

Settles: measured. The measure refutes the last 2 bits, 272 bytes worse: the states split the counts of the state maps. Both bins moved take 364 bytes off, under 0.03%. The runs v11 to v18 move the nearer bin alone, as v8 does, and each therefore compares with v8.

### The count limit, the last-2 APM's bits and the tree's levels, on english.dic's slice

Each run is against v8, with one change each. The runs **v11** and **v12** hold every counter's count at 60 and at 1,023 in place of 255. The run **v13** keys the APM of the last 2 bytes by 8 bits of their hash in place of 12, and adds two outputs. The runs **v14** and **v15** cut the stretch into 16 and 32 levels for the trees in place of 24.

| what | v8 | v11, limit 60 | v12, limit 1,023 | v13, 8 bits | v14, 16 levels | v15, 32 levels |
|---|---|---|---|---|---|---|
| P1 order 2 | 1,914,822 | 1,884,851 | 1,927,325 | 1,914,822 | 1,914,822 | 1,914,822 |
| P2 back-off k = 2, APMs | 1,697,489 | 1,704,494 | 1,698,727 | 1,697,489 | 1,697,489 | 1,697,489 |
| mean of the two trees | 1,490,878 | 1,517,431 | 1,485,347 | 1,490,878 | 1,496,325 | 1,495,269 |
| chain, then the APM by the last byte | 1,481,069 | 1,507,317 | 1,475,295 | 1,481,069 | 1,488,119 | 1,482,500 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,473,324 | 1,486,069 | **1,470,804** | 1,475,356 | 1,477,979 | 1,473,771 |
| chain to the last 2, and P5, ¾ and ¼ | | | | 1,475,152 | 1,478,848 | 1,474,247 |
| chain to the last byte, and P5, ⅔ and ⅓ | | | | 1,474,210 | 1,479,218 | 1,475,018 |

Settles: measured. One limit does not fit every counter. At 60 a model alone codes better (order 2, −29,971) and the trees worse (+26,553). At 1,023 the trees code better (−5,531) and a model alone worse.

Limit 1,023 takes 2,520 off the best; a limit for the models' slots apart from the limit of the trees and the APMs is the next run. The measure refutes 8 bits for the last 2 bytes, 2,032 worse than 12. When P5 joins, the chain to the last 2 refutes the chain that stops at the last byte. 24 levels refute both 16 and 32.

### A match of 16 bytes, and a third tree, on english.dic's slice

**v16** is v8 with a second match, keyed by a hash of the 16 bytes before, with its own counters by length. It sits beside the match of 6 bytes in each tree.

**v17** is v16 with a third tree, keyed by the byte so far. It pairs each counter with the history of another model, the long orders with the short ones. The chain runs on the mean of the three trees in stretch.

| what | v8 | v16 | v17 |
|---|---|---|---|
| P1 match of 16 bytes | | 3,886,625 | 3,886,625 |
| mean of the first two trees | 1,490,878 | 1,491,775 | 1,491,775 |
| third tree alone | | | 1,507,493 |
| mean of the trees | 1,490,878 | 1,491,775 | 1,481,821 |
| chain, then the APM by the last byte | 1,481,069 | 1,481,804 | 1,473,053 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,473,324 | 1,473,827 | **1,468,376** |

Settles: measured. The measure refutes the match of 16 bytes, 503 bytes worse. The third tree is worse alone than either tree before it. Yet the mean of the three takes 9,954 off the mean of two, and 5,451 off the best. The best is 1,468,376 bytes, 314,968 under xz -9e, in 475 s.

### Indirect models, on english.dic's slice

**v18** is v17 with two indirect models, each with its bit history and a place in each tree. One table takes the last 2 bytes as its key, and one takes 20 bits of a hash of the last 3 bytes. Each holds the 2 bytes that followed that key the last 2 times. Those 2 bytes with the last byte, or with the last 2 bytes, are the context.

| what | v17 | v18 |
|---|---|---|
| P1 indirect of the last 2 bytes: counter / bit history | | 2,200,939 / 2,228,569 |
| P1 indirect of the last 3 bytes: counter / bit history | | 2,421,187 / 2,427,051 |
| mean of the three trees | 1,481,821 | 1,480,722 |
| chain, then the APM by the last byte | 1,473,053 | 1,471,830 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,468,376 | **1,465,422** |

Settles: measured. The indirect models take 2,954 bytes off the best: 1,465,422 bytes, 317,922 under xz -9e and 301,044 under kcr. Their bit history codes worse than their counter alone, as the column model's does. The run took 576 s with six runs on the machine at once. Its time therefore does not compare with the runs before.

### The count limits apart, on english.dic's slice

The run v18 holds each counter at 255 counts. The runs **v19**, **v20** and v24 hold the counters of the tree cells and the APMs at 1,023. They hold the counters of the hashed slots at 60, 255 and 1,023.

| version | slots | trees and APMs | the best, chain to the last 2 and P5 |
|---|---|---|---|
| v18 | 255 | 255 | 1,465,422 |
| v19 | 60 | 1,023 | 1,462,566 |
| v20 | 255 | 1,023 | **1,462,520** |
| v24 | 1,023 | 1,023 | 1,462,578 |

Settles: measured. The gain is in the trees and the APMs: their limit of 1,023 takes 2,902 off. The limit of the slots moves the size by 58 bytes at most, and 255 is the best of the three.

### P12 by the last byte, on english.dic's slice

**v27** is v24 with P12's steps keyed in two ways. Step 0 takes the longest order as its key, as in v26. One step takes the last byte, on the output of step 0. One more step takes the last byte alone, on the same chance as step 0. Each step has the byte so far, the 20 bins and its own cells.

| what | bytes |
|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,462,578 |
| P12 by the longest order | 1,457,228 |
| P12 by the longest order, then by the last byte | 1,455,231 |
| P12 by the last byte alone | 1,455,647 |
| mean in stretch of P12 by the order and P12 by the last byte | **1,454,707** |

Settles: measured. The last byte is the better key alone. The mean of the two steps side by side beats the two in a row by 524. It codes 1,454,707 bytes, 7,871 under the chain, 328,637 under xz -9e and 311,759 under kcr. The run took 749 s with five runs on the machine at once.

### P12 by the match, on english.dic's slice

**v28** is v27 with v20's limits, the slots at 255 and the trees and the APMs at 1,023. It also has a fourth P12 step by the match on the same chance as step 0. Its context is the bucket of the match length and the bit the match expects.

| what | v27 | v28 |
|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,462,578 | 1,462,520 |
| P12 by the longest order | 1,457,228 | 1,457,270 |
| P12 by the last byte alone | 1,455,647 | 1,455,754 |
| P12 by the match alone | | 1,456,624 |
| mean of P12 by the order and by the last byte | 1,454,707 | 1,454,802 |
| mean of P12 by the order, the last byte and the match | | **1,454,581** |

Settles: measured. The step by the match takes 221 more off as a third in the mean: 1,454,581 bytes. The slots' limit of 255 is 58 better before P12 and 95 worse after it. At this size the choice of the slots' limit between 255 and 1,023 stays open.

### The fourth tree and P12 together, on english.dic's slice

**v29** is v28 with the fourth tree of v22.

| what | v28, 3 trees | v29, 4 trees |
|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,462,520 | 1,461,213 |
| P12 by the longest order | 1,457,270 | 1,455,835 |
| mean of P12 by the order and by the last byte | 1,454,802 | 1,453,277 |
| mean of P12 by the order, the last byte and the match | 1,454,581 | **1,453,145** |
| P10's coded bytes of the chain and P5 | 1,463,036 | 1,461,734 |

Settles: measured. The fourth tree's gain holds under P12, 1,436 bytes: 1,453,145 bytes, 330,199 under xz -9e and 313,321 under kcr. The run took 811 s with five runs on the machine at once.

### P9: english.dic before the stream, on english.dic's slice

fx2-cmix's `Pretrain` (`preprocess/preprocessor.cpp`) runs english.dic through the predictor before the stream: 5 header bytes, then the list, each newline turned into a space. Here v28 runs on english.dic from fx2-cmix's tree, 411,996 bytes, sha256 `4c8568cc…7d36215a`, each newline as a space and without the 5 header bytes. And again on that list followed by the slice. Each run is the same on the list whatever follows it. Each line's cost on the slice after the list is the cost of the two together less the cost of the list alone.

| what | the list alone | the two | the slice after the list | the slice alone | the list's gain |
|---|---|---|---|---|---|
| first tree | 126,483 | 1,630,187 | 1,503,704 | 1,506,267 | −2,563 |
| chain to the last 2, and P5, ⅔ and ⅓ | 120,499 | 1,581,312 | 1,460,813 | 1,462,520 | −1,707 |
| mean of P12 by the order and by the last byte | 119,798 | 1,572,655 | 1,452,857 | 1,454,802 | −1,945 |
| mean of P12 by the order, the last byte and the match | 119,804 | 1,572,397 | **1,452,593** | 1,454,581 | −1,988 |
| P10's coded bytes | 120,566 | 1,581,897 | 1,461,331 | 1,463,036 | −1,705 |

Settles: measured on the slice. The list before the stream takes 1,988 bytes off v28's best, 0.14%. The list ships in the decompressor already, and the warm-up therefore costs time and no byte.

Under v34, the same way:

| what | the slice after the list | the slice alone | the list's gain |
|---|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,458,412 | 1,460,813 | −2,401 |
| mean of the 6 P12 steps | **1,449,660** | 1,452,274 | −2,614 |
| P10's coded bytes | 1,458,903 | 1,461,315 | −2,412 |

Settles: measured on the slice. The warm-up's gain grows with the predictor, to 2,614 under v34: 1,449,660 bytes, 333,684 under xz -9e and 316,806 under kcr, the best on english.dic's slice.

Under v38, the same way:

| what | the slice after the list | the slice alone | the list's gain |
|---|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,455,774 | 1,457,630 | −1,856 |
| mean of the 6 P12 steps | 1,446,828 | 1,448,967 | −2,139 |
| mean of 3 second-layer steps | **1,444,812** | 1,446,975 | −2,163 |
| P10's coded bytes | 1,456,265 | 1,458,153 | −1,888 |

Settles: measured on the slice. Under v38 the warm-up takes 2,163 off: 1,444,812 bytes, 338,532 under xz -9e and 321,654 under kcr, the best on english.dic's slice. The long orders of v37 and v38 take part of what the warm-up gave v34.

### P12 by the last 2 bytes, on english.dic's slice

**v32** is v29 with a fifth P12 step on the same chance as step 0. Its context is 10 bits of a hash of the last 2 bytes, with the byte so far and the 20 bins. It has a table of its own.

| what | bytes |
|---|---|
| P12 by the last 2 bytes alone | 1,455,888 |
| mean of P12 by the order, the last byte and the match (v29) | 1,453,145 |
| mean of P12 by the order, the last byte and the last 2 bytes | 1,452,932 |
| mean of P12 by the order, the last byte, the last 2 bytes and the match | **1,452,783** |

Settles: measured. Each step by a new key takes more off as one more term of the mean. The step by the last 2 bytes takes 362 off the mean of three, on four trees.

### Five trees and four P12 keys, on english.dic's slice

**v33** is v32 on v30's five trees.

| what | v32, 4 trees | v33, 5 trees |
|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,461,213 | 1,460,813 |
| mean of P12 by the order and by the last byte | 1,453,277 | 1,452,749 |
| and by the last 2 bytes | 1,452,932 | 1,452,419 |
| and by the match | 1,452,783 | **1,452,303** |

Settles: measured. The gains of the fifth tree and of the fourth key add: 1,452,303 bytes, 331,041 under xz -9e and 314,163 under kcr, without P9's warm-up. The run took 913 s.

### P12 by the last 3 bytes and by the word, on english.dic's slice

**v34** is v33 with two more P12 steps on the same chance as step 0. Each has 10 bits of a hash and a table of its own. One takes the last 3 bytes as its key, and one the word so far.

| what | bytes |
|---|---|
| P12 by the last 3 bytes alone | 1,457,138 |
| P12 by the word alone | 1,454,723 |
| mean of the 4 steps of v33 | 1,452,303 |
| mean of the 6 steps | **1,452,274** |

Settles: measured. The two keys take 29 bytes off. An even mean of steps gains little past four, though the word alone is the best single key after the last byte.

### A second layer of P12, on english.dic's slice

**v35** is v34 with two ways on from the mean of the 6 steps. The first weights the 6 as P5 weights the models, each by 2^(−its cost) decayed by 1/16. Its context is the byte so far. The second is one more P12 step on the even mean. Its key is the place in the word, with the byte so far and the 20 bins.

| what | bytes |
|---|---|
| even mean of the 6 steps | 1,452,274 |
| the 6 weighted by 2^(−cost) | 1,452,123 |
| mean of the two | 1,452,211 |
| one more step on the even mean, by the place in the word | **1,450,717** |

Settles: measured. A second layer of P12 takes 1,557 bytes off the mean of the first, without the warm-up; weighting the steps by cost takes 151.

**v36** widens the second layer. Steps by the last byte and by the longest order run on the same mean, each in a table of its own. They sit beside the step by the place in the word. The even mean of the 3 follows. A third-layer step by the place in the word then runs on that mean.

| what | bytes |
|---|---|
| one second-layer step, by the place in the word | 1,450,717 |
| mean of 3 second-layer steps | **1,450,285** |
| a third-layer step on that mean | 1,450,346 |

Settles: measured. Three steps side by side take 432 more off than one, without the warm-up: 1,450,285 bytes. The measure refutes a third layer, 61 worse.

### Orders 10 and 12, on english.dic's slice

**v37** is v36 with two more hashed models, each with its bit history and a place in each tree. They are the last 10 bytes and the last 12 bytes. The inputs go from 36 to 40.

| what | v36 | v37 |
|---|---|---|
| P1 order 8: counter | 3,550,074 | 3,550,074 |
| P1 order 10: counter / bit history | | 3,652,554 / 3,529,743 |
| P1 order 12: counter / bit history | | 3,775,997 / 3,655,365 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,460,813 | 1,458,630 |
| mean of the 6 P12 steps | 1,452,274 | 1,449,947 |
| mean of 3 second-layer steps | 1,450,285 | **1,447,931** |

Settles: measured. The two long orders take 2,354 bytes off, without the warm-up: 1,447,931 bytes, 335,413 under xz -9e and 318,535 under kcr. On the first 300,000 bytes they cost 12; a long context pays only once the text holds its repeats. The run took 898 s.

**v38** is v37 with the last 16 and the last 24 bytes as two more hashed models; the inputs go to 44, and the pool to 5 GB.

| what | v37 | v38 |
|---|---|---|
| P1 order 16: counter / bit history | | 3,904,308 / 3,791,271 |
| P1 order 24: counter / bit history | | 3,960,608 / 3,852,108 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,458,630 | 1,457,630 |
| mean of the 6 P12 steps | 1,449,947 | 1,448,967 |
| mean of 3 second-layer steps | 1,447,931 | **1,446,975** |

Settles: measured. Orders 16 and 24 take 956 more off, without the warm-up: 1,446,975 bytes, 336,369 under xz -9e and 319,491 under kcr. The run took 1,008 s, 4,000,000 bytes at about 4 KB a second with other runs on the machine.

**v39** is v38 with two more hashed models: the last 32 bytes, and the bytes 4 to 8 back without the last 3. The inputs go to 48.

| what | v38 | v39 |
|---|---|---|
| P1 order 32: counter / bit history | | 3,978,879 / 3,871,409 |
| P1 bytes 4 to 8 back: counter / bit history | | 3,422,806 / 3,339,583 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,457,630 | 1,455,173 |
| mean of the 6 P12 steps | 1,448,967 | 1,446,312 |
| mean of 3 second-layer steps | 1,446,975 | **1,444,285** |

Settles: measured. The two take 2,690 off, without the warm-up: 1,444,285 bytes, 339,059 under xz -9e and 322,181 under kcr. On the first 300,000 bytes they cost 12. The run took 1,108 s.

**v40** is v39 with two more hashed models: the bytes 1 and 3 back without byte 2, and the bytes 2 to 5 back without the last. The inputs go to 52.

| what | v39 | v40 |
|---|---|---|
| P1 bytes 1 and 3 back: counter / bit history | | 1,986,760 / 1,946,707 |
| P1 bytes 2 to 5 back: counter / bit history | | 2,762,976 / 2,717,455 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,455,173 | 1,453,592 |
| mean of the 6 P12 steps | 1,446,312 | 1,444,931 |
| mean of 3 second-layer steps | 1,444,285 | **1,443,025** |

Settles: measured. The two take 1,260 off, without the warm-up: 1,443,025 bytes, 340,319 under xz -9e and 323,441 under kcr. Each pair of models adds about a tenth to the time: the run took 1,218 s.

**v41** is v40 with two more hashed models: the bytes 2 and 4 back, and the bytes 1, 2 and 4 back without byte 3. The inputs go to 56.

| what | v40 | v41 |
|---|---|---|
| P1 bytes 2 and 4 back: counter / bit history | | 2,477,474 / 2,453,959 |
| P1 bytes 1, 2 and 4 back: counter / bit history | | 2,140,593 / 2,104,415 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,453,592 | 1,451,612 |
| mean of the 6 P12 steps | 1,444,931 | 1,442,715 |
| mean of 3 second-layer steps | 1,443,025 | **1,440,732** |

Settles: measured. The two take 2,293 off, without the warm-up: 1,440,732 bytes, 342,612 under xz -9e and 325,734 under kcr. On the first 300,000 bytes they took only 80 off. The run took 1,501 s beside five other runs.

**v42** is v41 with `APM_BOTH` at 1: each APM moves both of its two nearest bins. The run v10 measured it at 364 off against v8, and the runs after v10 left it at 0.

| what | v41 | v42 |
|---|---|---|
| chain to the last 2, and P5, ⅔ and ⅓ | 1,451,612 | 1,451,714 |
| mean of the 6 P12 steps | 1,442,715 | 1,442,028 |
| mean of 3 second-layer steps | 1,440,732 | **1,439,797** |

Settles: measured. Both bins moved take 935 off the best, without the warm-up: 1,439,797 bytes, 343,547 under xz -9e and 326,669 under kcr. The chain alone is 102 worse; the P12 steps take more from the two-bin chain than they took from the one-bin chain. `APM_BOTH` is 1 by default from v43 on.

**v43** is v42 with two more hashed models: the bytes 1 and 4 back without bytes 2 and 3, and the bytes 3 to 6 back without the last 2. The inputs go to 60, and the pool to 6 GB.

| what | v42 | v43 |
|---|---|---|
| P1 bytes 1 and 4 back: counter / bit history | | 2,061,291 / 2,039,204 |
| P1 bytes 3 to 6 back: counter / bit history | | 3,056,059 / 2,995,882 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,451,714 | 1,449,581 |
| mean of the 6 P12 steps | 1,442,028 | 1,439,618 |
| mean of 3 second-layer steps | 1,439,797 | **1,437,359** |

Settles: measured. The two take 2,438 off, without the warm-up: 1,437,359 bytes, 345,985 under xz -9e and 329,107 under kcr. The run took 1,498 s beside other runs.

**v44** is v43 with two more hashed models: the bytes 1, 2, 5 and 6 back without bytes 3 and 4, and the bytes 3 and 5 back. The inputs go to 64.

| what | v43 | v44 |
|---|---|---|
| P1 bytes 1, 2, 5 and 6 back: counter / bit history | | 2,747,707 / 2,679,713 |
| P1 bytes 3 and 5 back: counter / bit history | | 2,776,050 / 2,748,907 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,449,581 | 1,448,156 |
| mean of the 6 P12 steps | 1,439,618 | 1,437,748 |
| mean of 3 second-layer steps | 1,437,359 | **1,435,348** |

Settles: measured. The two take 2,011 off, without the warm-up: 1,435,348 bytes, 347,996 under xz -9e and 331,118 under kcr. The run took 1,764 s beside other runs.

The runs from v18 to v44 measure every choice on 4,000,000 bytes, and the prize is 1,000,000,000. What a model is worth moves with the size of the text. These runs therefore rank choices for english.dic's slice and do not show what pays on enwik9.

### The time of the predictor, on the first 1,000,000 bytes of english.dic's slice

v45 is v44 with the bytes 2, 3 and 5 back and the bytes 4 and 5 back. `LEAN` at 1 computes only the path to the mean of the 3 second-layer steps and the coder, and skips the comparisons beside it. Each run had the machine to itself.

| build | time | bytes a second | mean of 3 second-layer steps |
|---|---|---|---|
| v45, every comparison | 466 s | 2,146 | 378,024 |
| v45, `LEAN` | 331 s | 3,020 | 378,024 |

Settles: measured. The comparisons are 29% of the time and change no byte. At 3,020 bytes a second, 10^9 bytes take 92 hours, about twice what R2 allows.

The rest of the time is the coder's reads of memory, near 460 a bit that miss the cache. Each bit reads 5 trees of 67 cells in tables of 43 to 386 MB. It reads 33 hashed models, each a slot, a check and a history from 3 arrays. It also reads about 25 cells of APMs and P12.

| build | time | bytes a second | mean of 3 second-layer steps |
|---|---|---|---|
| `LEAN`, no fifth tree | 285 s | 3,509 | 377,917 |
| `LEAN`, each slot's counter, history and check in one 8-byte record, and each tree's cells key first | 193 s | 5,182 | 378,024 |

Settles: measured. One tree is 46 s of the 331, and the five trees are therefore near 70% of the lean time. The record and the order of the cells change no byte and take 42% off the lean time. That is 2.4 times faster than every comparison: 10^9 bytes in 54 hours, still over R2. The decompressor takes as long again.

| build | time | bytes a second | mean of 3 second-layer steps |
|---|---|---|---|
| the record and key first, and a prefetch of each tree's first level and of every slot before the reads | 127 s | 7,880 | 378,024 |

Settles: measured. The cells of a tree's first level and the 33 slots do not hang on each other; asked for together, their reads from memory overlap. The prefetch changes no byte and takes 34% more off: 10^9 bytes in 35 hours.

| build | time | bytes a second | mean of 3 second-layer steps |
|---|---|---|---|
| and a prefetch of the 5 rows of the chain of APMs at the start of the bit | 121 s | 8,273 | 378,024 |
| and the 5 trees walked together, one level at a time, each level asked for in every tree before it is read | 86 s | 11,615 | 378,024 |

Settles: measured. A tree's levels hang on each other, but the trees do not. Walked one after another, a bit waits on about 35 levels of reads in turn, and walked together on about 7. No byte changes.

The times above are wall times. Other programs used the processor at up to 99% while some of them ran. The walk took 86 s once and 144 s once from the same source. The builds once more, one after another under the same load, each by the CPU time of its own process (`time_builds.ps1`):

| build | CPU time | bytes a second | mean of 3 second-layer steps |
|---|---|---|---|
| `LEAN` | 317 s | 3,155 | 378,024 |
| the record and key first | 188 s | 5,328 | 378,024 |
| and the prefetches, and the 5 trees walked together (v46) | **116 s** | 8,591 | 378,024 |
| v46, and both of the next bit's 33 slots asked for at each bit | 135 s | 7,386 | 378,024 |

Settles: measured. v46 is 2.7 times faster than `LEAN` with no byte changed: 10^9 bytes in 32 hours under this load. To ask for the next bit's 66 slots costs 19 s. The asks put the cells of the trees out of the cache, and v46 leaves them out.

| build | CPU time | mean of 3 second-layer steps |
|---|---|---|
| v46 | 129 s | 378,024 |
| v47: a node finds the mean of its two inputs only where its cell has seen fewer than 2 bits | **113 s** | 378,024 |
| v47 at `-O3 -march=native` | 128 s | 378,024 |

Settles: measured, one after another under the same load. v47 takes 12% off v46 with no byte changed: 8,850 bytes a second, 10^9 bytes in 31 hours. `-O3` and the instruction set of this machine take nothing off; the build stays at `-O2`. The same build gave 116 s and 129 s in two runs. A step under about 10% therefore does not show against the load.

### The coder and the decoder, on the first 1,000,000 bytes of english.dic's slice

The file `hutter_coder.c` is v47's path as a coder. For each bit the prediction gives the chance before the coder knows the bit. Once the coder knows the bit, the learn moves every table that the prediction read. Every read of a bit is of bytes before it, and the decoder therefore gives the same chances.

The coded file is the 4 bytes of the length, then the bytes of the 32-bit coder. The coder runs at the chance of the mean of the 3 second-layer steps. `round_trip.sh` codes, decodes and compares.

| what | bytes | time |
|---|---|---|
| Σ −log₂ p / 8 of v47's mean of 3 second-layer steps | 378,024 | |
| the coded file | 378,144 | 116 s to code |
| the decoded file, the same as the first 1,000,000 bytes | 1,000,000 | 122 s to decode |

Settles: measured. The decoder gives back each byte. The coded file is 120 bytes over the sum, 0.03%: 4 for the length and the rest for the coder. Coding and decoding take the same time, near 8,400 bytes a second under this load: 10^9 bytes in about 33 hours each way.

On aarch64 the two signed 128-bit divides of a P12 step call `__divti3` of libgcc. The build links no runtime, and the coder therefore does not link there. A divide by shift and subtract that truncates toward 0, as C's `/` does, takes their place and gives the same quotient.

With it the coder codes 1,000,000 bytes and decodes them to the same bytes on aarch64. It takes 128,715 ms to code and 118,849 ms to decode, with a peak of 6,476,800 KB. That run was on a stream in fx2's order, and its size is therefore not a result here.

Settles: the coder decodes on a second machine of a second architecture, at the same speed.

The second and third trees read 2 of the 9 key sets of their table. The P12 steps by order and by match read 9 and 64 of their 256 contexts. With each table at the size that it reads, the coded file of the first 1,000,000 bytes is the same 378,144 bytes. It decodes to the same bytes. The peak working set is 5,939 MB to code and 5,938 MB to decode, with 101 s and 116 s of CPU time.

Settles: measured. 4.43 GB of the 5.9 GB is the 33 tables of slots. A coder that keeps each coded byte cannot go below about 5.4 GB with enwik9's text of about 520 MB in memory, even with slots of 6 bytes.

**The coder with no trees.** The 5 trees go: P5's chance starts the chain of APMs, and the chain ends in its mean with P5. On the same 1,000,000 bytes, each decoded to the same bytes:

| build | coded bytes | CPU to code | CPU to decode | peak working set |
|---|---|---|---|---|
| with the 5 trees, 2^24 slots | 378,144 | 101 s | 116 s | 5,939 MB |
| no trees, 2^24 slots | 388,166 | 49 s | 50 s | 5,080 MB |
| no trees, 2^20 slots | 391,660 | 41 s | 40 s | 1,000 MB |

Settles: measured. The trees took half the time and 0.86 GB. Of the 1,000 MB at 2^20 slots, the P12 cells are about 600 MB, the slots 277 MB and the APMs about 150 MB. At 41 s for each 1,000,000 bytes, 10^9 bytes take about 11 hours.

**The cycles of each stage.** With `CODER_PROFILE=1` the coder counts the cycles of each stage of a bit. Each row is one build after the one above, at 2^20 slots, on the same 1,000,000 bytes, in millions of cycles. The load of the machine moves between runs. A pair therefore compares only where it ran back to back.

| build | slots | inputs | P5 | APMs | P12 first | P12 second | learn | byte end | coded bytes |
|---|---|---|---|---|---|---|---|---|---|
| no trees | 51,064 | 7,534 | 12,820 | 2,135 | 26,730 | 11,851 | 24,159 | 1,634 | 391,660 |
| a bucket of 16 slots for each half of a byte | 18,503 | 8,701 | 12,353 | 2,145 | 27,021 | 11,750 | 24,792 | 1,606 | 395,705 |
| P12 in 64 bits, no divide of 128 bits | 17,847 | 8,468 | 12,106 | 2,122 | 21,519 | 9,216 | 23,816 | 1,587 | 395,706 |
| P12's divides in IEEE doubles, back to back with the row above | 10,628 | 4,672 | 6,887 | 1,428 | 9,432 | 4,254 | 13,721 | 769 | 395,717 |
| the row above it, in the same quiet minute | 11,958 | 5,444 | 8,012 | 1,557 | 15,700 | 6,684 | 15,636 | 948 | 395,706 |

Settles: measured. A bucket holds the 15 slots of a half byte and its check in 128 bytes. A model therefore reads memory 2 times a byte in place of 8. That takes 64% off the slots for 1.0% more bytes.

P12's time was its divides and not its memory. At 64, 256 and 1,024 contexts for the hashed steps it took nearly the same time. With the divides in doubles it took 40% less. A prefetch of every row of P12 before P5 moved the time into P5 and took none off. The build with doubles codes in 24 s and decodes in 17 s of CPU time, gives back the same 1,000,000 bytes, and peaks at 1,000 MB.

### The coder in integers only, with no branch in the hot path, on the first 1,000,000 bytes of english.dic's slice

**i1** is the coder with P12's divides in 64-bit integers and no floating point anywhere. **j1** is i1 with no branch in the hot path:
- **Clamps and choices:** masks.
- **Tables made at the start:** the squash, the cost of a bit and the next bit history. Also the lowest bit set and the kind of each byte.
- **The renormalization:** a count of the shared top bytes, and one shift.
- **Output:** a stage written to the text after each block of 4,096 bytes.
- **P12's cells:** the read adds the prior, and a cell of zeros is therefore the prior. Each cell holds 3 sums in place of 4.

| build | coded bytes | code, CPU | decode, CPU | peak working set |
|---|---|---|---|---|
| P12's divides in doubles | 395,717 | 24 s | 17 s | 1,000 MB |
| i1, integers only | 395,706 | | | |
| j1, integers only, no branch | 395,706 | 25 s | 22 s | 856 MB |

Settles: measured. j1's coded file is i1's byte for byte, and it decodes to the same 1,000,000 bytes. The cells of 3 sums take 144 MB off the peak. With no branch it is not faster than the build with doubles, on a machine under load.

A profile of j1 on the Pi, on enwik9, gives 37.1% to coder_buckets_selected and 22.9% to coder_step_chance. It gives 18.9% to coder_bit_predicted and 15.8% to coder_bit_learned. The build **k1** is j1 that asks the memory for both possible buckets of the second half before the fourth bit codes. Each ran 6 times on the same 1,000,000 bytes, in turns with the other.

| build | coded bytes | code, wall, each run | least |
|---|---|---|---|
| j1 | 395,706 | 19,798, 19,418, 19,367, 23,114, 19,905, 20,568 ms | 19,367 ms |
| k1 | 395,706 | 27,918, 22,870, 19,721, 19,227, 19,628, 21,228 ms | 19,227 ms |

Settles: measured on this machine. k1's coded file is j1's byte for byte. The early fetch takes nothing off past the noise of the load here.

The build **l1** is k1 with P12's step in 2 divides in place of 3. The part is d² / 4s with a ceiling of 1, with d the sum of the errors and s the sum of the squared errors. The error is d times the part over the count. A clamp keeps d at 2^30 at most before the square.

| build | coded bytes | decoded the same bytes | P12 first, P12 second, learn, Mcycles, 2 runs each in turns |
|---|---|---|---|
| k1 | 395,706 | yes | 19,399, 8,376, 16,671; 23,443, 10,599, 21,259 |
| l1 | **395,680** | yes | 22,956, 9,986, 20,513; 18,298, 8,226, 19,500 |

Settles: measured, the bytes; not settled, the time. l1 codes 26 bytes smaller and decodes to the same 1,000,000 bytes. The machine was under a load that took each stage to 2 to 4 times its quiet cycles. Against the learn, whose code is the same in both, P12's first layer takes about 9% less in l1, inside the noise.

The same three builds ran on the Pi, on the first 1,000,000 bytes of enwik9. Each did 6 encodes, in turns, one process at a time with nothing else on the machine.

| build | coded bytes | round trip | least | middle two | most |
|---|---|---|---|---|---|
| j1 | 243,266 | yes | 21,108 ms | 21,247, 21,261 ms | 21,402 ms |
| k1 | 243,266 | yes | **20,998 ms** | 21,095, 21,132 ms | 21,301 ms |
| l1 | **243,235** | yes | 21,148 ms | 21,182, 21,391 ms | 21,547 ms |

Settles: measured on a quiet Pi. The early fetch of the second half takes 110 to 140 ms off each 1,000,000 bytes, under 1%. The buckets' time therefore does not go to the second half's reads. The step in 2 divides codes 31 bytes smaller and is not faster. The coder asks for the first half's buckets when the byte ends, with no work to cover the wait. No run measures that stall.

### Page order by category, on enwik9

The file enwik9 has 243,426 page starts, and their ids rise through the whole file. The order of the file is therefore the order of the id. The end of the file cuts the last page. Thus 243,425 pages are whole, and the cut page goes with the tail.

Of the pages, 145,200 have categories and hold 922,982,417 bytes. The 71,078 redirects hold 31,410,652, and 27,147 pages with no category hold 45,595,782. The file has no page of a category and no page of a template. The categories are therefore flat labels with no tree.

Each order moves whole pages and keeps the head first and the tail last. After the pages with categories it puts the pages with no category, then the redirects, each group by id. The measure is zstd -3 with a window of 2 GB on one thread, one pass of under a minute.

| order of the pages with categories | bytes |
|---|---|
| the file as it is | 309,518,239 |
| by id | 308,258,643 |
| by the page's first category, then id | 300,467,143 |
| by the page's category with the fewest pages, then id | 303,358,866 |
| by the page's category with the most pages, then id | **296,807,959** |
| by all the page's categories from the most pages to the fewest, then id | 298,882,509 |
| by the category with the most pages, the groups by the category that their pages hold most often after their own | 297,612,194 |
| by the category with the most pages, then id, and the redirects in the order of the page that each names | 296,850,606 |

Settles: measured under zstd. Redirects together take 1,259,596 off. Pages grouped by their category with the most pages take 12,710,280 off the file as it is, 4.1%. The decoder can make this order with no bits of its own. The ids give the order of the file, and the category lists, coded before the text, give the groups.

Inside a group, id order beats the order of the other categories by 2,074,550. Pages made near the same time sit near each other in text. Groups in the order of their names beat groups in the order of their most common other category by 804,235. Names such as "1990 births" and "1991 births" already sit side by side. Redirects in id order beat redirects in the order of their target by 42,647.

web_order.c takes each [[Category:X]] as one link key among the page's link keys, with the weight of any other link. It has no rule that groups pages by their category with the most pages.

### Page order by category under the coder, on enwik9

The coder is v48 with SLOT_BITS=20u, and it codes the whole of enwik9 in two orders. The two runs went at the same time on the Pi. Each time is therefore a time with a second run beside it. The 1 MB round trip of v48 passed; no run decoded either whole file.

| order of the pages with categories | bytes | time | peak |
|---|---|---|---|
| by id | 199,760,234 | 25,322,220 ms | 2,451,456 KB |
| by the page's category with the most pages, then id | **191,185,155** | 24,673,492 ms | 2,436,096 KB |

Settles: measured under the coder on the whole file. The order by category takes 8,575,079 off id order, 4.3%. Under zstd the same change took 11,450,684 off. The coder therefore keeps 75% of the zstd cut. The coder is slow: each run took near 7 hours.

### The stack of templates under the judge, on enwik9

stack.c takes the text of the templates out of the stream into a table and its cells, and enwik9 comes back byte for byte.

| what | bytes |
|---|---|
| plain | 281,077,593 |
| stacked body | 270,416,486 |
| table | 10,634 |
| cells | 3,289,708 |
| stacked, all 3 | **273,716,828** |

Settles: measured under the judge, and the figure mixes a loss into the gain. Of the 759,803 lines that it stacked, 360,073 were empty. A further 162 templates had no slot (}}, |-, ==History==), and each became a marker longer than its line. The file stack.c stacks a template only where it holds a run of digits or the page name.

The judge is a weak model of counts, and the cut under the coder is therefore smaller. The stack works on the templates, and the order by category works on where the pages sit. The two can therefore go together.

### The fixed stack under the judge, on the census pages of enwik9

The slice is enwik9's bytes from 450 MB to 550 MB, about 19,000 census pages. Each file comes back byte for byte.

| what | bytes |
|---|---|
| plain | 19,162,269 |
| stacked, cells by column | **15,157,882** |
| stacked, cells by row | 15,403,427 |

Settles: measured under the judge. The stack takes 4,004,387 off with the cells by column and 3,758,842 with the cells by row. The removal of the templates is therefore most of the cut, and the order by column adds 245,545. The judge has no match model. Only the coder can give the cut under the coder.

The same files under the coder, v48 with SLOT_BITS=20u, on the Pi:

| what | bytes | code time |
|---|---|---|
| plain | 10,530,580 | 2,094,841 ms |
| stacked, cells by column: body 8,663,720, table 1,747, cells 1,217,762 | **9,883,229** | **1,287,245 ms** |
| stacked, cells by row | 10,074,877 | |

Settles: measured under the coder. The stack takes 647,351 off with the cells by column and 455,703 with the cells by row. The order by column therefore adds 191,648. The judge's cut was 6 times the coder's; the judge has no match model, and the coder has 2. The stacked files code in 39% less time, because the coder has fewer bytes to code.

### A fifth tree, on english.dic's slice

**v30** is v29 with a fifth tree. It takes the second tree's pairs, the counters together and the histories together. Its key is the longest order seen and the byte so far. The chain of APMs runs on the mean of the five trees in stretch.

| what | v29, 4 trees | v30, 5 trees |
|---|---|---|
| the fifth tree alone | | 1,553,663 |
| mean of the trees | 1,473,794 | 1,473,796 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,461,213 | 1,460,813 |
| mean of P12 by the order and by the last byte | 1,453,277 | 1,452,749 |
| mean of P12 by the order, the last byte and the match | 1,453,145 | **1,452,668** |

Settles: measured. The mean of five trees is no better than the mean of four. Yet the chain on it takes 400 off and the end 477. The end codes 1,452,668 bytes, 330,676 under xz -9e and 313,798 under kcr. Each tree costs more time than the one before: the run took 964 s.

### A fourth tree, on english.dic's slice

**v22** is v24 with a fourth tree. It takes the first tree's pairs of a counter and its own history. Its key is the longest order seen and the byte so far. The chain of APMs runs on the mean of the four trees in stretch.

| what | v24, 3 trees | v22, 4 trees |
|---|---|---|
| the fourth tree alone | | 1,555,797 |
| chain, then the APM by the last byte | 1,465,742 | 1,463,439 |
| chain to the last 2, and P5, ⅔ and ⅓ | 1,462,578 | **1,461,046** |
| the same, P10's coded bytes | 1,463,095 | 1,461,538 |

Settles: measured. The fourth tree is the worst of the four alone, and yet takes 1,532 bytes off the best.

### P10, P12, P13 and P14, on english.dic's slice

**v26** is v18 with every count at a limit of 1,023, and four new parts that read its best chance and change no part before them:

- **P10.** A 32-bit carryless coder codes each bit at that chance, cut to 12 bits, and counts the bytes it writes, with its 4 bytes at the end.
- **P12** (after Midicoth, arXiv 2603.08771). A correction by counts. The key of each cell is the longest order, the byte so far and one of 20 bins of the stretch. Each cell holds the sums of the chances, the bits, the count and the squared errors. It has a prior of 32 counts at the middle of the bin.
- **The step of P12.** The chance moves by the cell's mean error. It moves in part where the squared error times the count is under 4 times the mean squared error. It does not move under 10 counts. The second step runs the same on the output of the first, with its own cells.
- **P13** (after Context Tree Switching, arXiv 1111.3182). In each context of the byte so far, Bayes' rule runs over the 36 inputs. A switch then moves each weight to the others at a rate of 1/n, 1/1024, 1/128 or 1/16. Each rate has its own weights.
- **P14.** Bayes' rule over P13's 4 rates, each weighted by 2^(−its whole cost) in that context.

| what | bytes |
|---|---|
| P5, decay 1/16, by the byte so far, in stretch | 1,616,426 |
| P13 at the rate 1/n: in chance / in stretch | 1,736,635 / 1,730,849 |
| P13 at the rates 1/1024, 1/128 and 1/16, in stretch | 1,689,682 / 1,649,890 / 1,637,462 |
| P14 over the 4 rates | 1,633,356 |
| chain to the last 2, and P5, ⅔ and ⅓: Σ −log₂ p | 1,462,578 |
| the same, P10's coded bytes | 1,463,095 |
| chain and P13 at 1/n, ⅔ and ⅓ / chain, P13 and P5, 2/4, 1/4 and 1/4 | 1,476,944 / 1,476,302 |
| chain and P14, ⅔ and ⅓ / chain, P14 and P5, 2/4, 1/4 and 1/4 | 1,463,717 / 1,472,953 |
| P12, 1 step | **1,457,228** |
| P12, 2 steps | 1,457,688 |

Settles: measured. A limit of 1,023 on every count takes 2,844 off v18, to 1,462,578. P12 takes 5,350 more off in one step, to 1,457,228 bytes, 326,116 under xz -9e and 309,238 under kcr. A second step gives 460 of it back. P10's coder writes 517 bytes over Σ −log₂ p / 8, 0.035%.

The measure refutes P13 and P14. Every switching rate codes worse than P5's decay of 1/16, the best of them by 16,930. Each join with them is worse than the join with P5 alone. The run took 912 s with five runs on the machine at once.
