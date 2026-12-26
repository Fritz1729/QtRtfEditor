# QtRtfEditor AGENTS.md

## Build & Test

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j$(nproc)
ctest --output-on-failure --test-dir build -C Release
```

Out-of-source into `build/`. Convenience wrapper: `./build.sh`. `-Wall` always enabled.

**Windows/MSVC:** pass `--config Release` to `cmake --build` and `-C Release` to `ctest`.

**Headless testing:** `QT_QPA_PLATFORM=offscreen`.

## Code Style

- **Coding rules are owned by the user.** The agent applies them but never adds to the list.
- **C++23**, Qt6 (Widgets, Test).

### Redundancy

- Avoid code duplication.
- No separator lines in comments.
- No comments that restate what the code already says.
- Minimize dependencies and code in headers.

### Language Constructs

- Use `const` wherever possible; `const_cast` only to add const
- Avoid `auto`; exceptions: structured binding and iterator declarations
- Raw pointers only as non-owning views; ownership always in `unique_ptr`; avoid `shared_ptr`
- `using namespace std` is acceptable in `.cpp` files

### Formatting

- 4-space indentation, no tabs
- Each statement on its own line
- `const` before the identifier; `*` and `&` attached to the type

### Naming Conventions

- Classes/Structs, Functions/Methods: `PascalCase`
- Class member variables: `_camelCase` (leading underscore) — only class members, not plain structs/POD
- Member prefixes: `p` (pointer), `up` (unique_ptr), `r` (non-const ref), `o` (std::optional); avoid type-redundant names. The `o` prefix also applies to local variables and parameters holding `std::optional` values (including vectors of optionals)

### Documentation

- `//` for inline notes. `/** @brief */` Doxygen on public APIs where the signature is insufficient.
- Include `@param`/`@return`/`@throws` unless obvious.
- Omit Doxygen where self-evident. Omit file-path comment lines.

## Commit messages

- One-liner unless the change clearly needs explanation.
- **AI-assisted commits** — add a footer naming the model that made the change: `Co-developed with: opencode (<model-id>)`, e.g. `Co-developed with: opencode (ripple-65b-preview)`. The harness exports no `MODEL` variable; take the model ID from the session context.

## Working Practices

- **Do not commit or push without explicit user approval.**
- Before committing, show `git diff --stat`, summarize changes, present the commit message, and ask for review.
- Do not change the user's design decisions without consultation.
- **Test-driven development:** write the test first. See [Tests](documentation/tests.md).
- **Roundtrip tests:** pure `Load → Save → AssertRtfIdentical` cases go in `tests/TestData/*.rtf` fixtures (run by `test_roundtrip`), not as inline unit tests. Keep inline unit tests only for what a fixture cannot express: `Different*`/`Semantic*` comparator tests and parser internals.
- **Merging fixtures:** merge fixtures only within a feature family whose cases are independent units (e.g. separate table rows or paragraphs sharing one code path). Keep separate files when features interact through document state (e.g. `\deff`/`\deftab` defaults), belong to different subsystems, or one file is skip-listed — merging loses the per-file failure isolation `test_roundtrip` reports.
