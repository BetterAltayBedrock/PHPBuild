# Vendored extensions

Upstream archived these repositories, so BetterAltay maintains its own copies here. Each keeps its original license. They started from these commits:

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

Extensions that are still maintained elsewhere are not copied. They are pinned in [`sources.lock`](../sources.lock), with any fixes in [`patches`](../patches).
