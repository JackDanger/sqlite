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

## Native page links

Under SQLITE_DANGER, the arm64 implementation in ../native/lib.dg unlinks
pages from the circular LRU on pin, reinserts unpinned pages at the front,
and removes recycled pages from their hash bucket. SQLite retains the group
mutex, eviction policy, memory allocation and ownership transfer. The
recyclable count belongs to the page's current cache, even when the LRU
anchor belongs to a group shared by several connections.

Z3 5.5.0 settled the single-page model's claims. This proof does not cover
the pointer layout, chain membership, counter arithmetic or cross-cache
ownership. The native build checks the offsets it uses in PgHdr1.
