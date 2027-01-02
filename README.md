# QR Code Generator for y-- (Ymm)

QR Code generation for y--, on Nayuki's QR Code generator library (C++). A code is an object you ask for its modules
and its text or SVG form; the segments a code is made of are objects too.

| Object | Made with | Methods and fields |
|---|---|---|
| `QRgen.QrCode` | `QrCode.encode_text(text, ecc?)`, `QrCode.encode_binary(bytes, ecc?)`, `QrCode.encode_segments(segments, ecc?, min_version?, max_version?, mask?, boost_ecc?)`, `QrCode(version, ecc, data_codewords, mask)` | fields `version`, `size`, `ecc`, `mask`; `get_module(x, y)`, `to_matrix()`, `to_text(border?, dark?, light?)`, `to_svg_string(border?, dark_color?, light_color?)`; constants `QrCode.MIN_VERSION`, `QrCode.MAX_VERSION` |
| `QRgen.QrSegment` | `QrSegment.make_numeric(digits)`, `make_alphanumeric(text)`, `make_bytes(bytes)`, `make_eci(value)`, `make_segments(text)`, `QrSegment(mode, num_chars, data_bits)` | `mode()`, `mode_bits()`, `char_count_bits(version)`, `num_chars()`, `num_bits()`, `data_bits()`; statics `is_numeric(text)`, `is_alphanumeric(text)`, `total_bits(segments, version)` |

Enums: `QRgen.Ecc` (`LOW`, `MEDIUM`, `QUARTILE`, `HIGH`: about 7, 15, 25 and 30 percent of the code may be damaged) and
`QRgen.SegmentMode` (`NUMERIC`, `ALPHANUMERIC`, `BYTE`, `KANJI`, `ECI`).

Every library function of the upstream library is covered. Both objects free their memory when no longer used.
`qrcodegen.hpp` and `qrcodegen.cpp` are Nayuki's original files.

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
    let q = QRgen.QrCode.encode_text("https://example.org", QRgen.Ecc.MEDIUM)
    println(q.version, q.size)
    println(q.to_text())                 ~ the code as text, for a terminal
    let svg = q.to_svg_string()          ~ the code as an SVG document
    println(q.get_module(0, 0))          ~ one module: true is dark

    ~ full control: segments, version range, mask, no automatic level boost
    let S = QRgen.QrSegment
    let segs = [S.make_numeric("0123456789"), S.make_alphanumeric("AB:1")]
    let fixed = QRgen.QrCode.encode_segments(segs, QRgen.Ecc.LOW, 5, 10, 3, false)
    ~ or by name: QRgen.QrCode.encode_segments(segs, %min_version = 5, %max_version = 10, %mask = 3, %boost_ecc = false)
    println(fixed.version, fixed.mask)
}
```

Every call checks its arguments: a text that is too long, a character a mode cannot hold, a version or mask out of
range, a wrong type, or a closed object raises an error, never a crash.

Changed from the first version: the flat functions are gone (`GenerateQRcode(text, ecc)` is `QrCode.encode_text(text, ecc)`,
`EncodeBinary` is `QrCode.encode_binary`, `EncodeSegments` is `QrCode.encode_segments`, `SegmentNumeric` is
`QrSegment.make_numeric`, `Segments(text)` is `QrSegment.make_segments(text)`, `IsNumeric` is `QrSegment.is_numeric`),
the constants `ECC_LEVEL_LOW` ... are `Ecc.LOW` ..., the fields `Version`, `Size`, `CorrectionLevel`, `Mask` are
`version`, `size`, `ecc`, `mask`, `BoolArray` is `to_matrix()` (a list of rows), `module` is `get_module`, `toText` is
`to_text`, `toSvg` is `to_svg_string`, and a segment's `mode()` is a `SegmentMode` member instead of a string.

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

## Code of other projects

The library contains the QR Code generator library by Project Nayuki on every system. The copy is `qrcodegen.hpp` and `qrcodegen.cpp`. MIT licence: the text is in the header of `qrcodegen.hpp`; see also [the project page](https://www.nayuki.io/page/qr-code-generator-library).

## License

This project is licensed under the same license as the **y--** programming language. See the [LICENSE](LICENSE) file for details.
