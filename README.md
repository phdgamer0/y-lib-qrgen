# QR Code Generator for y-- (Ymm)

High-quality QR code generation library for y-- powered by Nayuki QR Code Generator.

## Installation

This library is an official external module for the **y--** (**Ymm**) programming language. You can install it effortlessly via **`yenv`**:

```bash
yenv install qrgen
```

This will automatically clone the repository, build the shared library (`liby-qrgen.so` / `y-qrgen.dll`), and register it in `~/.yenv/lib/`.

## Usage

```ymm
import QRgen

define function main(): {
    let q = QRgen.GenerateQRcode("https://example.org", QRgen.ECC_LEVEL_MEDIUM)
    println(q.Version, q.Size)
    println(q.toText())                 ~ the code as text, for a terminal
    let svg = q.toSvg()                 ~ the code as an SVG document
    println(q.module(0, 0))             ~ one module: true is dark

    ~ full control: segments, version range, mask, no automatic level boost
    let segs = [QRgen.SegmentNumeric("0123456789"), QRgen.SegmentAlphanumeric("AB:1")]
    let fixed = QRgen.EncodeSegments(segs, QRgen.ECC_LEVEL_LOW, 5, 10, 3, false)
    println(fixed.Version, fixed.Mask)
}
```

Read the constants through the module (`QRgen.ECC_LEVEL_HIGH`): after `import * from QRgen` the bare name works
when the source is run, but `ymm -c` does not know it yet.

## Building and testing

The library is written on [`y-lib-kit`](../y-lib-kit) (`ymmlib.hpp`). With `y---lang` and `y-lib-kit` next to this
folder: `bash ../y-lib-kit/libtest.sh . ../y---lang` builds it, runs `tests/` on the VM, from `.ymc` and as a
native executable, and rewrites `docs/` from the library's own declarations.

## Documentation

Full documentation, including manual pages and reference texts, are available in the [`docs/`](docs/) directory:
- `qrgen.txt`: plain text reference
- `qrgen.man`: man page
- `qrgen.json`: the same content for tools (language server, strict checker)

You can view the documentation using:
```bash
man -l docs/qrgen.man
```

## License

This project is licensed under the same license as the **y--** programming language. See the [LICENSE](LICENSE) file for details.
