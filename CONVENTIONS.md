# Conventions

The rules a change is reviewed against. Several are enforced mechanically
(named below); the rest are enforced in review.

## Language and platforms

* C++20, no extensions (`CMAKE_CXX_EXTENSIONS OFF`). Code must build and pass
  tests on Linux, macOS, and Windows (GCC, Clang, AppleClang, MSVC) — the CI
  matrix is the arbiter.
* American English in identifiers, comments, messages, and docs.

## Naming

* `snake_case` for everything: types, functions, variables, concepts,
  enumerators, namespaces, file names. Members carry an `m_` prefix. No
  CamelCase, no Hungarian.
* Files are named after the primary type they declare (`source_stack.h`
  declares `source_stack`).
* Module naming: source types live flat in `nucleus::` with a module-prefixed
  name (`xml_source`, `env_source`, `argv_source`, `runtime_source`); operations
  scoped to one module live in that module's namespace
  (`nucleus::xml::emit_document`); implementation details live in `detail`
  namespaces. Each module's public headers install under `nucleus/<module>/`.
* Enums map to text through an exhaustive `switch` with no `default:` and an
  `"unknown"` return after it, so adding an enumerator warns at every mapping.

## Formatting

`.clang-format` (derived from the project's CLion code style) is authoritative
for layout; the include order below is the one rule it cannot express, so
`SortIncludes` is off. The version is pinned rather than floored: the gate runs
clang-format 18, and with no column limit a different release reads the
alignment settings differently and returns a different verdict on the same tree.
A contributor whose local formatter is not that version still gets every other
step of the example contract gate, which names the version it found and the
`clang-format-18` package to install and reports the format step as not
verified; the blocking check on a pull request is what decides. The shape it
encodes:

* 4-space indent, spaces only; continuation and constructor-initializer lines
  indent 8.
* No enforced column limit: authored line breaks are preserved. Wrap by
  judgment and match the surrounding code.
* Braces on the next line for functions, classes/structs/enums/unions, control
  statements, and case blocks; `else`/`catch` on their own line. Namespace
  braces stay on the declaration line, and namespace members are not indented.
* One enumerator per line. Case labels indent one level inside the switch;
  short case statements may sit on one line and are column-aligned.
* `&` and `*` bind the declarator: `const std::string &name`.
* `template<typename T>` without a space; no space before statement or call
  parentheses (`if(cond)`); a space before the range-for colon
  (`for(const auto &x : xs)`).
* Constructor initializer lists break before the colon; when chopped, the
  break goes before each comma.
* Consecutive assignments and trailing comments may be column-aligned.

## Headers

* Header guards, never `#pragma once`, on the format
  `HPP_GUARD_<NAMESPACE>_<FOLDER>_FILENAME_H`. No comment on the closing
  `#endif`, and no `// namespace x` comment on a closing brace.
* Include order: project includes (quoted) first, third-party second, standard
  library third — one blank line between these sections. Within a section,
  group by folder with a blank line between groups; in the project section the
  file's own subsystem group comes first; for a test under `tests/<x>/` that is
  its own directory (includes spelled `<x>/...`), not the module it tests.
  Within a group, sort by file-name length, shortest first, ties
  alphabetically. Only a header that must come before another may break this
  order. `.clang-format` sets `SortIncludes: Never` so the formatter cannot
  fight this rule.
* A `.cpp` may rely on the headers its own header includes; any other unit
  includes every header, project or standard, whose names it uses.
* A public header (`lib/<module>/include/`) must never include a private one
  (`lib/<module>/src/`). Enforced: `public_surface_test` compiles every public
  header together with only the public include roots, and
  `public_header_self_containment_test` compiles each one alone.
* The core is format-agnostic: nothing under `lib/core/` may name a document
  format or include a module adapter header. Enforced: `core_purity_check`
  (CTest gate and `scripts/core_purity_check.sh` in CI).
* Every public header is analyzed by clang-tidy: each module's
  `lib/<module>/src/nucleus/<module>/tidy_anchor.cpp` includes all of its public
  headers, unconditionally and built with the project's warning flags. Enforced:
  `tidy_anchor_check`, and a test configure fails on a module without an anchor
  target.

## Comments

The default is no comment — names and signatures carry the meaning. Write one
only when it does something code cannot:

* cites a source (paper, RFC, standards clause, bug report, URL);
* names a non-obvious algorithm or technique so a reader can look it up;
* states a real but invisible contract, invariant, ordering, side effect,
  tradeoff, or workaround — in one or two sentences.

Never restate a name, signature, or control flow; never narrate sections.
A comment that says what the next line already says is noise: delete it.

## Errors

* No fallible operation reports failure by throwing: the rule governs the public
  API's error channel, not a `-fno-exceptions` build. A wrong-state `value()` or
  `error()` throws `std::bad_variant_access`, as `std::expected`'s `value()`
  throws on misuse; RTTI and `std::any` are used where typed values need them.
* Every fallible operation returns `nucleus::expected`; failures carry
  `nucleus::error` — an `errc` code naming the failure class plus the verbatim
  human-readable reason. New failure paths attach the correct `errc`, and
  internal code may catch a standard-library throw at a seam and convert it.
* `nucleus::expected` stays the project's own type on the C++20 floor and moves
  to `std::expected` at a C++23 floor, not on `__cpp_lib_expected`, which would
  let the building and the consuming standard library disagree on the public
  type. The move changes the public and the thrown type: a breaking release.
* Every `expected` result is checked, including in tests and examples.
* Errors are loud and named. Never degrade silently, never swallow a failure,
  never report a misleading class (a syntax error is not a range error).
  Host-supplied callables (converters, registration policies) traffic in plain
  message strings; the engine attaches the code at the seam.
* `noexcept` is written only on move constructors, move assignment, `swap` and
  destructors, where the standard library or the language relies on it, and
  nowhere else. An override keeps the specifier its standard-library base
  declares.

## Design

* Follow the idiom of the standard library, asio, and boost: value semantics,
  RAII, concepts at extension seams (with type erasure where heterogeneity is
  needed), mutable-builder-to-immutable-product lifecycles. Prefer a policy or
  concept seam over inheritance only when it genuinely wins, not dogmatically.
* Entry points borrow, they do not consume: a `const configuration_space &`
  and a reusable `source_stack &`.
* Mechanism in core, policy in host: the core keeps only its own built-in
  reservations, the reserved tree-tokenizer names and the `nucleus`
  identity-group prefix, and leaves every further vocabulary, reservation, or
  namespacing rule to the host.
* Domain-neutral vocabulary everywhere a user can see (code, docs, examples,
  tests): generic names like `server`, `cluster`, `host`, `port`. Never
  reference any particular embedding application.

## Tests

* Catch2. Every behavior change carries a test; every error path asserts both
  the `errc` and the message content a user would see.
* Tests assert behavior — values, provenance, error identity — not
  implementation detail.
* A verification claim needs a falsifier: sanitizer builds carry trip tests
  that prove the tool is armed, golden suites carry an intentional-divergence
  fixture, the version is pinned by a test against all of its declarations.
  When you add a guarantee, add the check that fails when it stops holding.
* A known defect is pinned until it is fixed, with one of three markers: a
  `TEST_CASE` tagged `[known_failing]` and `[!shouldfail]` together, a
  `bool known_failing_<invariant>(` rule in a test source or header, or a
  `nucleus_add_known_failing_process(` entry in a `tests.cmake` for a defect
  that hangs or exhausts memory. The fix deletes the marker in the same change.
  Enforced: `known_failing_markers` refuses either tag without the other, and
  every marker, which `ctest -R known_failing_markers -V` lists. Work that pins
  defects before it fixes them sets the mode in `tests/known_failing/tests.cmake`
  to `report` until the last one is fixed.

## Commits and branches

* Message format, with one logical change per commit:

  ```
  {Prefix}: {summary sentence}.

  - {what was done}
  - {another item if applicable}
  ```

  Allowed prefixes: `Feature`, `Fix`, `Refactor`, `Build`, `Docs`, `Examples`,
  `Optimization`, `Test`, `WIP`. Use `WIP` if the commit does not compile.
  Single-item commits may omit the bullet list.
* No issue-tracker IDs, project-management keys, or planning references in
  commits, code, comments, docs, or examples.
* Branching: `master` (releases) &larr; `develop` (integration) &larr;
  `milestone/<version>` (work). Work lands on the milestone branch and merges
  milestone &rarr; develop &rarr; master. `develop` is never deleted. CI runs on
  pushes to `master`, `develop` and `milestone/**`, and on pull requests into
  `develop` and `master`.
* Never tag, merge, or force-push around `.gitignore`.

## Versioning

* Pre-1.0 SemVer: a minor bump may break. The CMake package writes
  `SameMinorVersion` compatibility accordingly.
* The version is declared in `project()`, the `version.h` macros, and
  `version()`; `version_test` pins all three together — bump all or fail.
