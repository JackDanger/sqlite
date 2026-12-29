# Page-cache pin and recycle model

`pin_recycle.dg` reduces `src/pcache1.c`'s shared `PGroup` protocol to one
page and one client plus a reclaimer. `pcache1Unpin` puts a page on the LRU
list, and fetch/release may recycle an unpinned LRU page while holding the
PGroup mutex. The mutation lets the reclaimer discard a pinned page. The
invariants require a pinned or actively used page to remain resident.

Run `danger check`, `danger test`, and `danger audit` on this model. This
models the pin/reclaim rule only. It omits multiple cache groups, cache size
limits, hash/LRU pointer consistency, allocator failures, and actual page
contents or disk I/O.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
