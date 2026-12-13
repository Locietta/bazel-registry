# Locietta/bazel-registry

Personal Bazel Central Registry (BCR)-compatible module registry for `Locietta` projects (`lighter`, `lilia`, and future libraries).

## Usage

Layer this registry above `engrave-music/bazel-registry` and the official BCR in your root `.bazelrc`:

```text
common --registry=https://raw.githubusercontent.com/Locietta/bazel-registry/main
common --registry=https://raw.githubusercontent.com/engrave-music/bazel-registry/main
common --registry=https://bcr.bazel.build/
```

Then declare modules in `MODULE.bazel`:

```starlark
bazel_dep(name = "lighter", version = "0.7.0")
```

For local testing against a checkout of this registry:

```text
common --registry=file:///path/to/bazel-registry
common --registry=https://raw.githubusercontent.com/engrave-music/bazel-registry/main
common --registry=https://bcr.bazel.build/
```

## Modules

| Module | Version | Source | Notes |
| --- | --- | --- | --- |
| `curl` | `8.23.0.locietta.2` | `curl/curl` | Static HTTP/HTTPS + HTTP/2 (`nghttp2`) + gzip (`zlib`); Schannel on Windows, mbedTLS on POSIX (`xclang`-ready) |
| `libuv` | `1.53.0` | `libuv/libuv` | Static async I/O library with `xclang` MinGW and Linux flags |
| `lighter` | `0.7.0` | `Locietta/lighter` | Pure C++23 modules (`:core`, `:async`, `:http`) on Loia 0.23.0 and hermetic `@libuv` / `@curl` (`-fno-exceptions -fno-rtti`) |
| `mbedtls` | `3.6.8.locietta.1` | `Mbed-TLS/mbedtls` | Static TLS 1.3 / PSA crypto library with pthread locking enabled on POSIX |
| `stb` | `0.0.0-20241109-28d546d.locietta.1` | `nothings/stb` | `stb_image`, `stb_image_resize2` (patched sRGB table lookup UB), `stb_image_write` |

## Validation & Publishing

Validate registry schema, LF endings, `MODULE.bazel` headers, and SRI hashes:

```bash
python scripts/validate_registry.py
```

Run the end-to-end smoke test (builds and runs `smoke/` against this local registry checkout):

```bash
pixi run smoke
```

Publish a tagged GitHub release of a module:

```bash
python scripts/publish_module.py lighter <version>
```
