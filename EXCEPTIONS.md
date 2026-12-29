# Size-ceiling exceptions

The project instructions set a 200-line ceiling on a file and a 25-line ceiling on a function, and
say the only sanctioned over-limit units are the ones listed here. This is that list.

The ceilings are stated in the project instructions rather than in `CONVENTIONS.md`, which is
otherwise the authoritative style spec. That split is worth closing; until it is, the instructions
are the source for the two numbers used below.

Entries come in two kinds, and the distinction matters:

**Sanctioned** units are ones where the ceiling is deliberately waived, with a reason. Going over
is the right answer for them and no one should decompose them to make a number go down.

**Carried** units are simply over the ceiling and not yet decomposed. They are recorded here so
the debt is visible and countable rather than implied by silence. Being listed is not permission:
the carried tables are expected to shrink, and a unit joins one only because the work has not
happened yet.

Nothing is sanctioned today. Every entry below is carried.

## Regenerating this file

The tables are mechanical, and each command below reproduces exactly one of them, row for row and
in the order printed. Recount rather than trusting them.

Library files over the line ceiling:

```
find lib \( -name '*.h' -o -name '*.cpp' \) | sort \
  | xargs wc -l | awk '$2 != "total" && $1 > 200 { print $1, $2 }' \
  | sort -k1,1rn -k2,2 | awk '{ print $2, $1 }'
```

Test files over the line ceiling:

```
find tests \( -name '*.h' -o -name '*.cpp' \) | sort \
  | xargs wc -l | awk '$2 != "total" && $1 > 200 { print $1, $2 }' \
  | sort -k1,1rn -k2,2 | awk '{ print $2, $1 }'
```

CMake units over the line ceiling. Tracked files only, so a build tree or a fetched dependency
under the working directory cannot contribute rows:

```
git ls-files '*.cmake' '*CMakeLists.txt' | sort \
  | xargs wc -l | awk '$2 != "total" && $1 > 200 { print $1, $2 }' \
  | sort -k1,1rn -k2,2 | awk '{ print $2, $1 }'
```

Example files over the line ceiling:

```
find examples \( -name '*.h' -o -name '*.cpp' \) | sort \
  | xargs wc -l | awk '$2 != "total" && $1 > 200 { print $1, $2 }' \
  | sort -k1,1rn -k2,2 | awk '{ print $2, $1 }'
```

Library functions over the function ceiling, aggregated per file:

```
find lib \( -name '*.h' -o -name '*.cpp' \) | sort \
  | xargs ctags --output-format=json --fields=+ne --languages=C++ --c++-kinds=f -o - \
  | jq -s -r '[.[] | select(._type == "tag" and .kind == "function")
               | {f: .path, len: (.end - .line + 1)}]
              | map(select(.len > 25)) | group_by(.f)
              | map({f: .[0].f, n: length, longest: (map(.len) | max)})
              | sort_by(-.longest, .f) | .[] | "\(.f)\t\(.n)\t\(.longest)"'
```

`tests/cmake/check_local_size_growth.cmake` reads this file. A unit within both ceilings passes;
a unit over one passes only when a table below records a figure it does not exceed, and is refused
outright when no row names it. The gate uses the same tool and the same thresholds as the recipes
above, so a row's figure and a gate measurement of the same unit are the same number.

The gate reads rows by shape, not by section, and it skips everything between fence markers. The
recipes above therefore stay documentation however closely they come to resembling a table, and an
example row written to illustrate the format grants nothing to the unit it names. A row must sit
outside a fence to count, and no unit may appear twice under one metric: a duplicate is a fatal
error rather than a silent first-match win.

Adding a row is therefore the only way past a ceiling, which is to say it is also a bypass. It is
accepted as one because it cannot be done quietly: the row is a diff a reviewer reads, arguing for
the exception in the same change that takes it. Growing past a figure already recorded needs the
row edited, which is the same diff again. The same diff is the only check on a figure raised above
what its unit measures: the gate reports that slack but does not refuse it, an accepted risk.

The measurements below were taken with Universal Ctags 6.2.1 and jq 1.8.2 at the head of the
current working branch.

## Where the count stands

| | Over the line ceiling | Over the function ceiling |
|---|---|---|
| Before the resolution-context and schema-registry decomposition | 46 units | 62 functions in 25 files |
| Now | 45 units | 30 functions in 18 files |

Two units left the register: `resolution_context.h` fell from 1890 lines to 196, and
`schema_registry.h` from 534 to 178. The twenty-nine units split out of them are all inside both
ceilings, so none joined. The fifteen over-ceiling functions those two files held — ten and five —
are gone with them. The figure has since fallen by two more: `config.h` and
`configuration_space.cpp` each measure one fewer over-ceiling function than the register had
recorded.

It has since fallen by two again. `multispace_argv_source.h` left the function table when its
view's pull was rewritten to read shared state, which also took the file from 238 lines to 205, and
`configuration_space.cpp` measures one over-ceiling function fewer and 663 lines where it had 671.

Three units have since joined, all of them contract tests that rename the example entry point they
include. Declaring that renamed entry point is one line each, and each of the three was within a
line of the ceiling already.

A fourth has joined that is not a test. `examples/composition/plugin_spaces.cpp` crossed the ceiling
when its one packed 245-character definition was broken into the multi-line form the rest of the
file uses, and it is the first example the register carries.

One unit has since left. The tests build script fell from 721 lines to 97 when the test tree was
reorganized into one directory per subject and each directory took a build fragment of its own.
None of the twenty-eight fragments is over the ceiling, so none joined in its place.

Two more have since left a table each. `completion.cpp` fell from 239 lines to 116 when the
completion generator's schema-to-model projection moved into a unit of its own; it keeps a row in
the function table, with one over-ceiling function of 39 lines where it had two and a longest of
60. The bash emitter's script assembly was decomposed, which took `bash_emitter.h`'s one
over-ceiling function, 51 lines, out of the function table. The six library headers the
completion work added are all inside both ceilings, so none joined.

`completion.cpp` has since left the function table too. Help generation was decomposed into
helpers inside the ceiling, and its longest function now measures 21 lines.

Three over-ceiling functions have since gone, one each from `xml_source.cpp`,
`schema_query_context.h` and `configuration_space.cpp`, when every path came to be canonicalized
by one rule. The units split out are inside both ceilings. `schema_query_context.h` has since
left the function table: it now asks the schema's projection for a node's role instead of deriving
it. `xml_source.cpp` has since left both tables, because the walk over the elements of a document
became a class of small functions in a unit of its own. `configuration_space.cpp` keeps a row.

`token_cycle_test.cpp` has since left the test-file table, at exactly 200 lines. `token_lexer.cpp`
and `tree_resolver_scope.cpp` each measure one over-ceiling function fewer, because the parsing of a
token's head and the lookup of a reference target became functions of their own.

The "before" figures needed a correction before they could be compared against. The earlier
tables covered C++ files only, while the gate has always measured CMake units by name as well;
the two CMake units over the ceiling were therefore absent from a register that claimed to be the
whole list. They are counted in the 46 above; one of the two is listed below still, and the other
has since fallen back under the ceiling.

Nothing else about the baseline was wrong. Re-running the commands above against the tree as it
stood before the decomposition returned every C++ row the earlier tables recorded, values and per
file function counts included; the only discrepancy was the order of two test files tied at 202
lines, which the earlier recipe left to an unstable sort and the tie-break above now fixes. So the
missing CMake units were the sole correction the baseline needed.

## What the two trees outside `lib/` may register

Outside `lib/` the register holds two tables, both of line counts: one for test files and one for
example files. Neither tree has a function table, and the function table below covers library units
only. That asymmetry is deliberate rather than an oversight.

No function outside `lib/` may be registered. A function over the 25-line ceiling in `tests/` or in
`examples/` has exactly one remedy, which is to be decomposed; there is no row for it to take and
none may be added. That half is a ratchet and the ratchet is the point: because no function row can
be added, the gate refuses any change whose file listing contains a unit outside `lib/` with an
over-ceiling function, and the only way through is to bring that unit into compliance first.

The grant is to line counts only. An example file may be recorded over the 200-line ceiling when
splitting it would harm the file, and the reason is stated beside it: a worked walkthrough is read
top to bottom, and splitting one breaks the order the reader follows, which is the whole point of
the file. That is the kind of reason this accepts, and it is a reason a reviewer can disagree with
in the diff that takes the row. Packing lines wide to hold a file under its ceiling is not a remedy
and never was — it is what produced the collision between this register and the formatter.

The test-file table records line counts only. Those thirty-two units are carried debt, and that
table is expected to shrink rather than grow; where it has grown, the reason sits beside it.

The test tree carries one exemption, and only the test tree. A Catch2 test-case body — the block a
`TEST_CASE`, `SCENARIO`, `TEMPLATE_TEST_CASE` or `TEST_CASE_METHOD` macro introduces — is held to a
ceiling of its own instead of the 25-line function ceiling, which is a guideline for it rather than
a gate. A body over 60 lines is refused outright and nothing may excuse it: there is no
test-function table here and none may be added. Ordinary functions under `tests/` keep the 25-line
ceiling, again with no row available. The 200-line file ceiling is unchanged everywhere.

The exemption reaches neither of the other trees. In `lib/` the 25-line ceiling stays hard and a
register row remains the only escape; in `examples/` it stays hard with no escape at all, since the
example grant reaches line counts and nothing else.

It exists because ctags emits no function tag for a macro-introduced body, so until the gate was
taught to walk them by brace depth it had measured none of the lines holding nearly all the test
logic. Of the 2190 bodies under `tests/` the median is 11 lines and the longest is 60, so 60 refuses
what no readable scenario needs while leaving setup-heavy integration cases room.

The test-case-body exemption moves no figure in "Where the count stands". Those count registered
units and the exemption adds no row, so the before-and-after numbers stand exactly as measured. The
example grant above is not in that position: it adds a row and moves the line-ceiling figure by one,
and the figure recorded there is a fresh measurement rather than the old one adjusted.

## Sanctioned

None.

## Carried — library files over the 200-line ceiling

11 of 243 units.

| File | Lines |
|---|---|
| `lib/core/src/nucleus/resolve/configuration_space.cpp` | 661 |
| `lib/core/include/nucleus/detail/expected.h` | 543 |
| `lib/core/include/nucleus/config.h` | 487 |
| `lib/core/include/nucleus/schema/converters.h` | 392 |
| `lib/core/include/nucleus/config_space.h` | 298 |
| `lib/core/src/nucleus/resolve/chain_walker.h` | 284 |
| `lib/core/src/nucleus/tokenizer/resolver_scope.cpp` | 272 |
| `lib/core/src/nucleus/tokenizer/tree_resolver_scope.cpp` | 259 |
| `lib/core/src/nucleus/tokenizer/token_lexer.cpp` | 218 |
| `lib/core/include/nucleus/schema/schema.h` | 217 |
| `lib/argv/include/nucleus/argv/multispace_argv_source.h` | 204 |

## Carried — test files over the 200-line ceiling

32 of 462 units. Test units are held to the same ceiling.

Two rows here rose to close the pathname expansion the generated bash completion performed
over its own candidates, and one of the two rose again for the zsh description escaper.
`tests/completion/completion_test.cpp` grew by the four emitted lines the pinned golden now
carries, which is the whole point of pinning it: a change to the emitted script that does not
move the golden is a change no reviewer sees. `tests/completion/smoke_test.cpp` grew by three
cases that drive the generated script under a real shell with the working directory seeded to
match a candidate, and then by one that pins the emitted `_arguments` spec construct by
construct. The bash defect was invisible to every text assertion that file already held — the
emitted text was correct and the shell rewrote it one stage later — so a shorter test there is
one that proves nothing, and compressing a case means dropping the seeding that is the case.
The zsh case is long because it pins the emitted spec construct by construct, with one assertion
for each construct it neutralizes. `tests/completion/smoke_test.cpp` has since given its
shell-driving helpers to a support header shared with the ordinal completion test, which
shortened it.
`tests/completion/completion_test.cpp` rose again when every generated bash script began carrying
the quote tracker and the line lookup, which its golden pins, and again when the tracker's cursor
guard came to read only the current word, and to find where that word starts on the line.

The three newest rows are contract tests that rename the example's entry point through the
preprocessor so it cannot collide with the test runner's own. That rename leaves the renamed
function defined but never declared, which a missing-prototype diagnostic refuses. For two of the
three, the declaration that makes it legal is the single line that carried the unit past the
ceiling.

The third, `tests/example_contracts/plugin_spaces_contract_test.cpp`, was at 199 and the
declaration alone left it at exactly 200, needing no row. It takes one because of a second line: a
blank that ends an `AlignConsecutiveDeclarations` run so the declaration below it is not
column-padded. That blank is load-bearing across formatter versions rather than cosmetic. Measured
on the pinned tool and on the newer one the development host carries, the padded form this file
held before is clean under clang-format 18 and rejected by 22, while the form with the blank is
accepted by both. A unit only one version will leave alone is a unit that changes under whoever
saves it next, which is the local-and-CI divergence this register exists to keep visible. The line
is the price of the file being stable under both, and the row is the price of the line.

Four rows rose by one line each when the test units came to include `<cstddef>` for the
`std::size_t` they name, the standard-header rule the library units already follow.

Thirteen rows rose by one to five lines when every include block was put in the project's include
order, which separates each folder group from the next with a blank line.

Thirty-two rows rose by one to fourteen lines when each test unit came to include every project
header whose names it uses, rather than reaching them through another header. Those lines are the
whole of each rise. The nine units the same lines would have carried past the ceiling were split
instead, each into a second source of the same test executable, so none of them joined.

| File | Lines |
|---|---|
| `tests/config_source/inherit_chain_test.cpp` | 1126 |
| `tests/keyspace/repeated_container_test.cpp` | 822 |
| `tests/schema/typed_element_test.cpp` | 814 |
| `tests/config_node/config_node_test.cpp` | 782 |
| `tests/argv/source_test.cpp` | 609 |
| `tests/schema/typed_shape_test.cpp` | 523 |
| `tests/schema/repeated_element_test.cpp` | 475 |
| `tests/system/integration_shape_test.cpp` | 433 |
| `tests/keyspace/strain_scope_policy_test.cpp` | 405 |
| `tests/xml/keyed_projection_test.cpp` | 341 |
| `tests/schema/registry_test.cpp` | 333 |
| `tests/query/selector_test.cpp` | 322 |
| `tests/schema/constraint_group_test.cpp` | 312 |
| `tests/completion/completion_test.cpp` | 311 |
| `tests/runtime/load_front_door_test.cpp` | 297 |
| `tests/resolve/resolution_test.cpp` | 289 |
| `tests/schema/keyed_composition_test.cpp` | 282 |
| `tests/schema/enforcer_test.cpp` | 273 |
| `tests/completion/smoke_test.cpp` | 257 |
| `tests/tokenizer/token_resolution_test.cpp` | 247 |
| `tests/config_source/discovery_test.cpp` | 241 |
| `tests/tokenizer/pkey_tokenizer_test.cpp` | 236 |
| `tests/xml/keyed_selection_test.cpp` | 236 |
| `tests/error/expected_test.cpp` | 229 |
| `tests/system/multi_source_test.cpp` | 224 |
| `tests/config_source/source_stack_test.cpp` | 220 |
| `tests/collection_shapes/identity_pool_scope_test.cpp` | 216 |
| `tests/example_contracts/pkey_tokenizer_contract_test.cpp` | 215 |
| `tests/example_contracts/constraint_groups_contract_test.cpp` | 213 |
| `tests/example_contracts/plugin_spaces_contract_test.cpp` | 213 |
| `tests/query/instance_addressing_test.cpp` | 205 |
| `tests/config_source/source_handle_test.cpp` | 204 |

## Carried — CMake units over the 200-line ceiling

1 of 84 units.

| File | Lines |
|---|---|
| `lib/CMakeLists.txt` | 270 |

A CMake unit carries the line ceiling only. The gate measures function spans by running ctags
restricted to C++, which yields nothing for a CMake script, so there is no function column to
fill. That is the intended behavior and not a gap in the gate.

## Carried — example files over the 200-line ceiling

1 of 33 units.

An example is a worked walkthrough read top to bottom; splitting it breaks the order the reader
follows, which is the whole point of the file. The row below is granted on that reason and on
nothing else. `plugin_spaces.cpp` crossed the ceiling when the one packed 245-character definition
it carried was broken into the multi-line form the rest of the file uses, which is what both the
formatter and readability ask of it. The three lines are not bought back by packing something else,
and narrowing the example is not available either: the aggregate example gate asserts this
example's output, so a shorter walkthrough would mean editing the gate that checks it.

| File | Lines |
|---|---|
| `examples/composition/plugin_spaces.cpp` | 203 |

## Carried — library functions over the 25-line ceiling

30 functions across 18 files. Listed per file, since a file's largest function is the one that
sets the decomposition problem.

| File | Functions over ceiling | Longest |
|---|---|---|
| `lib/core/src/nucleus/resolve/chain_walker.h` | 2 | 74 |
| `lib/core/src/nucleus/tokenizer/tree_resolver_scope.cpp` | 3 | 66 |
| `lib/core/include/nucleus/schema/converters.h` | 2 | 65 |
| `lib/core/src/nucleus/tokenizer/tokenizer.cpp` | 1 | 63 |
| `lib/core/src/nucleus/tokenizer/resolver_scope.cpp` | 3 | 62 |
| `lib/core/src/nucleus/tokenizer/builtin_tokenizers.cpp` | 1 | 60 |
| `lib/core/include/nucleus/config.h` | 1 | 52 |
| `lib/core/include/nucleus/config_source/feature_gate.h` | 2 | 47 |
| `lib/core/src/nucleus/tokenizer/token_lexer.cpp` | 3 | 46 |
| `lib/argv/include/nucleus/argv/cli_surface.h` | 1 | 45 |
| `lib/core/src/nucleus/resolve/configuration_space.cpp` | 3 | 39 |
| `lib/argv/include/nucleus/argv/argv_source.h` | 1 | 38 |
| `lib/core/include/nucleus/diagnostics/key_suggester.h` | 2 | 33 |
| `lib/core/src/nucleus/query/query.cpp` | 1 | 33 |
| `lib/core/include/nucleus/config_source/extension_registry.h` | 1 | 32 |
| `lib/core/src/nucleus/tokenizer/scope_keys.cpp` | 1 | 30 |
| `lib/core/include/nucleus/keyspace/keyspace.h` | 1 | 29 |
| `lib/core/src/nucleus/tokenizer/named_args.cpp` | 1 | 28 |

## Carried — construction-rule deviations

Not a size ceiling, but debt of the same kind and worth counting in the same place. The project
instructions say a member is initialized in its constructor's initializer list, never in its
declaration.

The table below is **not** a tree-wide count, and reading it as one would be a mistake. It records
exactly the members the resolution-context decomposition relocated verbatim rather than fixed, so
that the movement stayed reviewable as movement. One qualifies on that basis.

Others exist outside that scope and are not listed, counted, or waived here — `anchor::m_invalid`
in `lib/core/include/nucleus/schema/anchor.h`, `cli_flag::m_text` in
`lib/core/include/nucleus/schema/cli_flag.h`, `argv_source::m_policy` and `argv_source::m_log` in
`lib/argv/include/nucleus/argv/argv_source.h`, and `chain_walker::m_depth` in
`lib/core/src/nucleus/resolve/chain_walker.h`, among others. Every one sits in a class that does
have a constructor, so none is constrained the way `layered_handle` below is. A tree-wide recount
needs a parser rather than a grep and has not been attempted; until one is done, no total for the
tree should be quoted from this page.

| Member | Unit |
|---|---|
| `layered_handle::cached_batch` | `lib/core/src/nucleus/resolve/resolve_types.h` |

`layered_handle` is constrained. It is an aggregate, brace-initialized at its construction
site in `lib/core/src/nucleus/resolve/configuration_space.cpp`; giving it a constructor to hold
the initializer would make it a non-aggregate and break that site. Fixing it therefore means
changing the caller, which the decomposition deliberately avoided doing anywhere.

These are counted, not waived. `Sanctioned` above stays empty.
