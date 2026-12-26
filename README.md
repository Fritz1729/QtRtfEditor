# QtRtfEditor

A **QTextEdit subclass with partial RTF support** for Qt6.

> **Early development.** The library is ready for testing but should not
> yet be trusted to preserve document data.

Designed for round-trip interoperability between Qt `QTextEdit` and
Delphi `TRichEdit` — both use RTF for clipboard and file I/O but
employ different formatting conventions. The library detects
TRichEdit-generated RTF and exports in the same style,
so Delphi applications can re-import the data correctly.

## Scope

- **RTF I/O**: Load and serialize RTF data, preserving
  Delphi TRichEdit formatting conventions.
- **Protected text ranges**: `\protect` character format — cursor
  skips over protected text, preventing any edit within it.
- **Subclassing**: All critical methods are virtual,
  enabling application-specific extensions.
- **Dual licensing**: LGPL-3.0-or-later or GPL-3.0-or-later.

For detailed feature coverage, see [Documentation](documentation/README.md).
For integration and usage examples, see [Usage Guide](documentation/usage.md).

## Quick Start

```bash
# Build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Run demo
./build/demo/demo

# Tests
cd build
ctest --output-on-failure
```

## Credits

Development relied heavily on:

- **Local LLM** usage (main models: [Glimmer 1.5 30B](https://huggingface.co/collections/meta-models/muse-glimmer-15), [Qwen 3.8 27B](https://www.qwencloud.com/models/qwen3.8-27b), [Qwen 3.6 27B](https://www.qwencloud.com/models/qwen3.6-27b))
- **[OpenCode](https://opencode.ai)** as a harness

The following more mature projects provided valuable reference material:

- **[Ted](https://github.com/mdedoes/Ted)** — stable RTF standalone editor for Linux (written in C)
- **[Calligra RTF filter](https://github.com/KDE/calligra/tree/master/filters/words/rtf)** — parser used by KDE
