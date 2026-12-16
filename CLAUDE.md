# Cup Island

A Dynamic Island for Windows: a standalone C++/WinRT app (Win32 + Composition).

## Read first
- `ARCHITECTURE.md`: layout, data flow, coding rules. Short; read it before changing code.
- `src/core/island.h`: the state machine API, the heart of the app.
- `src/core/provider.h` + `content.h`: how data sources put things on the island (ARCHITECTURE.md → Providers).
- Specs: `docs/technical-requirements.md` (cited as **TR §n**), `docs/provider-platform-spec.md` (**PS §n**).
  Read only the section you need.
- `docs/design-rules.md`: which text styles, button sizes and spacing to use on cards and widgets.
- `docs/decisions/`: why non-obvious things are the way they are. Check here before "fixing" something odd.

## Build and test
- Core + tests (Linux/macOS; use this in Linux sessions):
  `cmake --preset core && cmake --build --preset core && ctest --preset core`
- Full app (Windows only): `.\build.ps1 -Run` (Release) or `-Debug -Run`; presets `windows` / `windows-debug` (Ninja + MSVC). `platform/` and `app/` can't be built on Linux.
  Before changing how visuals animate, read `docs/decisions/008-composition-animation-handoffs.md`: Composition behaves in ways the code alone won't tell you.
  Before changing how text or icons look (weight, contrast, "pixelated"), read `docs/decisions/220-text-painted-in-its-own-shade.md`: DirectWrite shapes a glyph's edges for the colour it is drawn in, so text is painted in its own shade, never white and tinted. A test render must go through the app's own path (mask and tint) to show what the app draws.

## Branches
- Name a branch after its feature, in kebab-case with no prefix: `spring-motion`, `file-index`.
  Never a generated name (`claude/ecstatic-galileo-55frn0`): if a session was given one, create the feature-named branch and push there instead.
- One feature per branch; the PR title says the same thing as the branch name.

## Rules
- Logic goes in `src/core/` (pure: no Windows headers, no I/O, no clock reads). Platform code only translates.
- Provider logic that doesn't need WinRT (content building, decisions) lives in `src/providers/` and is tested on Linux.
- Every state rule change gets a line in `tests/scenarios/*.scenario`. Run the tests before committing.
- Sizes, timings, limits and colours: fields in `src/core/tokens.h`, values in `assets/tokens.json` (live-reloaded). Never hard-code them.
- Must run on Windows 10 1809+ as well as Windows 11 (decision 015): check an API's minimum client version; anything newer is looked up at runtime with a fallback, never linked directly.
- Plain C++20 subset: structs + free functions, enum class, variant/optional. No macros, no template metaprogramming.
- Files ~300 lines max; headers are short and commented. Comments say why, and cite TR/PS/decisions.
- Don't read `build/`.
