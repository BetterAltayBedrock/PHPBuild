# Extensions maintained here

[`nethernet`](nethernet) is our own: the transport that players connect through.

Upstream archived the repositories of the others, so BetterAltay maintains its own copies here. Each keeps its original license. They started from these commits:

| Extension | Upstream | Commit |
|---|---|---|
| `chunkutils2` | [pmmp/ext-chunkutils2](https://github.com/pmmp/ext-chunkutils2) 0.3.5 | `036b4afb300ce09d84f28508c141cdce87fcfeed` |
| `encoding` | [pmmp/ext-encoding](https://github.com/pmmp/ext-encoding) 1.0.0 | `93fb62407015c7f59bd20b95b18f2a7e93956954` |
| `leveldb` | [pmmp/php-leveldb](https://github.com/pmmp/php-leveldb) 0.3.0 | `88071eb1b1eae96af043229104b9d813f7cbe40c` |
| `libdeflate` | [pmmp/ext-libdeflate](https://github.com/pmmp/ext-libdeflate) 0.2.1 | `64fa04d0d8e0323d0a0701ccb2c3714b14a7e5f9` |

## Changes from upstream

- PHP 8.6 removed `XtOffsetOf`, `zval_dtor`, `ZVAL_IS_NULL`, `ZEND_PARSE_PARAMS_THROW` and `zend_parse_parameters_none_throw`. The code now uses their replacements.
- Two `chunkutils2` tests accept the anonymous class name as PHP 8.6 prints it.
- `leveldb` no longer carries its generated `doc` folder.
- `chunkutils2`: `LightArray` rejects light levels outside 0-15 and payloads of the wrong size, which used to end the process or read past the payload. `PalettedBlockArray` rejects palette entries that are not integers, and block values and bits-per-block that do not fit, instead of truncating them. Its constructor cannot be called twice.
- `encoding`: unserializing a `ByteBufferReader` or `ByteBufferWriter` checks the offset, which could point outside the buffer. Weak references to them are cleared when they are destroyed.
- `leveldb`: iterators and snapshots that outlive their database on shutdown no longer crash. `LevelDBIterator::destroy()` and `LevelDBSnapshot::release()` no longer keep the database open. Objects cannot be cloned or constructed twice. Options must be arrays (or null), range keys must be strings, and released snapshots and write batches that were not constructed throw instead of crashing. The cache of `block_cache_size` is freed with its database, and the option arrays that are passed in are no longer modified.
- `libdeflate` frees its buffer if compression fails.

Known limitation, not changed: do not use the `comparator` option of `leveldb` on a server. LevelDB also calls the comparator from its own background thread when it compacts the database, and PHP code cannot run on that thread. The process crashes when a compaction calls it, and compactions start on their own once enough data was written.

Extensions that are still maintained elsewhere are not copied. They are pinned in [`sources.lock`](../sources.lock), with any fixes in [`patches`](../patches).
