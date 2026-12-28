# The workbook is the ledger

**Purpose:** One place that writes down every experiment on enwik9 beside what is behind it. A reader then knows at a glance which claims a check proves and which a run measures. The reader also knows which have code and no measurement, and which are still only theory.

**Scope:** `workbooks/hutter/`: enwik9, the first 10^9 bytes of the English Wikipedia dump of 3 March 2006 (MD5 `e206c3450ac99950df65bf70ef61a12d`), and enwik8, its first 10^8 bytes. The front end that turns the XML into streams, and the predictor and coder that code them. No part of the predictor is a neural model. It has no LSTM and no transformer, and no weight in it moves by gradient. The binary carries no weights from an offline run.

## How an entry is retained

Every claim carries one status, and the status says what backs it:

| status | what it means |
|---|---|
| **proved** | an exact check ran over the whole set and found no exception; the count is given |
| **measured** | a number was taken on named samples; the number is given, and whether it survived |
| **built** | the code exists and runs; no measurement yet says whether it helps |
| **theory** | stated, not built |
| **refuted** | measured, and the measurement went against it; retained, with the number, and not tried again blind |
| **not so** | fails on its own arithmetic, or breaks a rule of this work, before anything is measured; retained, with the reason |

A claim changes status only when a run changes it, and the ledger names the run. The ledger deletes nothing. An idea that failed stays, with the number that failed it.

## Entries

| file | what it holds |
|---|---|
| [hutter_table.md](hutter_table.md) | the parts of fx2-cmix and the job each does, the rule each part of this work keeps to, and every experiment in a block: what it is, how it is measured, what decides it, and its status |
| [ledger.md](ledger.md) | every measurement on enwik8 and enwik9, in the order it was taken, with its samples and its result |
