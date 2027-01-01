# Shipped implementations

The concrete source and emitter modules nucleus ships, each a worked
realization of the seams in [Seams you extend](api-extending.md) — both for
direct use and as a model for your own. Every source is a plain struct
satisfying the [source concept](api-extending.md#source_concept) by duck
typing; none inherits from anything.

| Module | Source type | Emitter namespace | Header root | CMake target | Kind |
|--------|-------------|-------------------|-------------|--------------|------|
| xml     | `nucleus::xml_source`     | `nucleus::xml`  | `nucleus/xml/`     | `nucleus::xml`     | compiled (pugixml, private) |
| env     | `nucleus::env_source`     | `nucleus::env`  | `nucleus/env/`     | `nucleus::env`     | header-only |
| argv    | `nucleus::argv_source`    | `nucleus::argv` | `nucleus/argv/`    | `nucleus::argv`    | header-only |
| runtime | `nucleus::runtime_source` | —               | `nucleus/runtime/` | `nucleus::runtime` | header-only |

Each module target links `nucleus::nucleus` transitively. The xml module is
built when `NUCLEUS_BUILD_SOURCE_XML=ON` (the default).

## Contents

- [`xml_source` — the document source](#xml_source)
- [`env_source` — a flat source](#env_source)
- [`argv_source` — the CLI-flag source](#argv_source)
- [`runtime_source` — the programmatic source](#runtime_source)
- [The emitters: `config_emitter` realizations](#emitters)
- [`log_sink_f`, `log_sink_s` — log_sink adapters](#log_sink_adapters)

---

<a id="xml_source"></a>
## `xml_source` — the document source

`#include "nucleus/xml/xml_source.h"` · target `nucleus::xml` · satisfies
[`config_source`](api-extending.md#source_concept) plus both optional
affordances (`projects_source`, `inheriting_source`)

The reference document source, backed by pugixml. The xml module is the only
place pugixml is reachable: it is privately linked and nothing of pugixml
appears in the public headers, so the core never sees it.

```cpp
struct xml_source_options {
    enum class input_kind { string, file };
    input_kind  kind = input_kind::string;
    std::string data;  // XML text when kind==string; file path when kind==file

    static xml_source_options of_string(std::string text);
    static xml_source_options of_file(std::string path);
};

class xml_source final {
public:
    static xml_source from(xml_source_options options);

    static capability_descriptor capabilities();
    config_source_result pull();
    xml_source &with_space_name(std::string_view name);
    void apply_projection(const schema_projection &projection);
    inherit_declaration inheritance() const;   // callable after pull()
};
```

How it realizes the seams:

- **Tree → keyspace.** Nested elements become `/`-separated key paths; an
  element's attributes and pure-text leaf children (plain character data or
  CDATA sections) become values, except for the attributes `inherit` and `extend`, which are
  [inheritance grammar](#xml_inheritance). The root element name anchors the path; under
  `with_space_name` it is checked and left out, so the children and the attributes
  of the root are top-level keys. The walk caps element nesting at 64 levels;
  deeper documents are rejected as malformed. It caps a key path at 4,096 characters too,
  because each entry holds its whole path. The path is the one the reader builds, with its
  separators, the ordinals of repeated containers and the text of primary keys; a root name
  that is left out does not count, and neither does a grammar attribute. A longer path is
  refused with `errc::malformed_source` at the element that gives it, or that carries the
  attribute that gives it.
- **Attributes of the root.** They are read like those of any other element, with and
  without a space name. `inherit` is grammar there, and so is `extend` on a root that is a
  [keyed instance](#keyed_root); no other attribute is. A namespace
  declaration is an attribute like any other, so a schema that does not declare
  `xmlns`, `xmlns:xsi` or `xsi:schemaLocation` refuses it with
  `errc::schema_violation`.
- **Errors.** A failed `pull()` distinguishes an unreadable file
  (`errc::unreadable_source`) from a malformed document
  (`errc::malformed_source`). For a malformed document the message holds the
  reason and the line and column, counted in characters from 1 in the original
  text, so the place is the same in every encoding.
- **Document checks.** Before the walk the reader checks what no schema can change.
  The document has exactly one root element, and nothing stands beside it but
  comments, processing instructions, the declaration, the DOCTYPE and white space.
  Every character is one that [XML 1.0](https://www.w3.org/TR/xml/#charsets) allows,
  judged after decoding, so a NUL character is refused in every encoding. The reader
  reads UTF-8, UTF-16, UTF-32 and latin1; bytes that are not valid in the encoding are
  refused.
- **Declared encodings.** UTF-16 and UTF-32 are recognized by the first bytes, whatever the
  document declares. For any other document the reader knows the names `UTF-8`, `UTF8`,
  `ISO-8859-1` and `latin1`, in any case. Without a declaration the text is UTF-8, and a
  UTF-8 byte order mark outweighs a declared latin1. A document that declares another name,
  `UTF-16` and `US-ASCII` included, loads if all its bytes are ASCII; otherwise it is refused
  with `errc::malformed_source` at its first byte above 0x7F, even in a comment, because the
  reader cannot tell which character that byte means. An encoding that writes every character
  in 7 bits, such as UTF-7, cannot be told from ASCII, so its text loads as it stands:
  `+AOk-` stays `+AOk-`. The declaration may stand only at the start of the document, where a
  byte order mark or white space before it does no harm. Anywhere else, behind a comment, a
  DOCTYPE or an element, inside either of the last two, or behind a first declaration, it is
  refused with `errc::malformed_source` at its place, whether it names an encoding or not. So
  is one that writes the name in capital letters, `<?XML`, at the start too. A declaration at
  the start may hold only `version`, `encoding` and `standalone`, each at most once. With
  anything else in it, such as `Encoding="GBK"`, the `/` of `<?xml/ encoding="GBK"?>`, a
  quotation mark or a `=` that belongs to no value, or one of the two or white space inside the
  value of `version` or `standalone`, the reader cannot tell the encoding, so a
  document in 8-bit text that also holds a byte above 0x7F is refused in the same way at the
  first such byte.
- **Attribute lists.** An attribute-list declaration (`<!ATTLIST`) in the DOCTYPE is refused
  with `errc::malformed_source` at its place, because it can give an attribute a default or
  change its value, and the reader applies neither. The same text in a comment, a processing
  instruction or a quoted literal does not count. A reference to a parameter entity, such as
  `%d;`, is refused in the same way: the reader never expands it, so an attribute list in the
  text of the entity would be lost without an error. Write the declarations out in its place.
  A parameter entity that is declared and not referred to does no harm. A conditional section
  (`<![IGNORE[` or `<![INCLUDE[`) is refused at its place too: XML allows none in the DOCTYPE of
  a document, and a quotation mark in it could hide an attribute list. An external subset is
  never read, so an attribute list there has no effect either.
- **View-node model.** Every value is a view into the pugixml document arena
  (zero-copy), and `pull()` pins that arena in the batch's `retained_buffer` —
  the [buffer lifetime contract](api-extending.md#buffer), honored. This is the
  model to copy for any arena-backed parser.
- **Capabilities:** `{ nesting, duplicate_keys, comments, ordering }`. Not
  `typed_scalars` — XML text is untyped until a schema interprets it. `duplicate_keys`
  says that a document can carry several instances of a repeated element. It never
  permits two values of an element that does not repeat.
- **Projection.** `apply_projection` retains what the schema says about siblings: which
  elements repeat, and which container has a primary key, so the walk renders one
  instance per key value. Without a projection every second sibling of one name is
  refused. The projection carries the declared nodes too, which is how the walk tells a
  declared child of an anonymous instance from a key segment.
- **Names given twice.** An element gives each name once, by an attribute or by a child,
  unless the name is that of a repeated element or of a keyed container, whose children
  may occur any number of times. An attribute beside a child of its name is refused even
  there. The refusal holds under every schema, an empty one included, and names both
  places: `'server/host' is given twice, at line 3, column 5 and line 9, column 5`, with
  `errc::malformed_source`.
- **Primary keys.** The reader refuses a key that cannot name an instance before it
  emits an entry, and stops at the first such key: one that holds a `/`, equals a
  declared child, is shaped like an ordinal, or is empty is an `errc::schema_violation`,
  as from every other source. It reads the key as written, because that text becomes
  the path segment, so a `/` inside a token counts too: `name="${rel:auth/user}"` is
  refused, `name="${rel:port}"` is not. An instance written `name="${env.K}"` is selected
  by that text, not by the value of `K`, even though it loads as `name=a` when `K` is `a`.
- <a id="keyed_root"></a>**A keyed instance as the root.** Without a space name the root may
  itself be the container that holds the primary key. If it gives its key, as an attribute or
  as a child, it is read as that instance, just as it would be inside another root: a
  selection finds it, the [scope policy](api-using.md#keying) covers it, and `extend` is
  valid on it. So under the default policy a later layer that names the same instance, a
  document or a flat source with `server/a/port`, neither replaces a value of it nor adds
  one, and a flat source below the document that names it leaves out the values of the
  document. A flat path without the key, `server/port`, is a value of the template and does
  neither. A root without the key is a template. The attribute `inherit` of a root never
  gives a key; where the key field has that name, write the key as a child element.
- **Empty elements.** An element without text, such as `<tls/>`, stores nothing when the
  schema declares children beneath it, and the empty string when it is a leaf. On a
  container it is passed on as `value::empty_element()`, which makes the container present
  for [constraint groups](constraint-groups.md#absent-containers). A CDATA section is text
  even when it is empty, and so is white space written as a reference such as `&#32;`, so
  either one in a container is refused like any other value there. An undeclared element
  is always passed on, also when it is empty or holds only empty containers, so the load
  refuses it instead of losing it. A repeated container element without an attribute, a
  child element or character data, such as `<node/>`, is refused with
  `errc::malformed_source`, in every instance and whatever is selected:
  `the repeated element 'cluster/node[0]' is empty, at line 1, column 10`. One that holds
  only empty containers, `<node><tls/></node>`, is an instance, and its required fields are
  judged. A repeated leaf without text is the empty string, and `<server/>` on the
  container that holds the primary key adds nothing.
- <a id="xml_inheritance"></a>**Inheritance.** It is the only shipped source that participates in
  inheritance chains, via two grammar attributes:
  - `inherit=` on the **document root** populates `inheritance()`:
    `inherit="path/to/parent.xml"` → `kind::parent_path` (the chain walker
    fetches the named file through `load_options::make_document`);
    `inherit="none"` → `kind::opt_out`; absent → `kind::inherit_default`.
    Placing `inherit=` on any non-root element is a loud parse error.
  - `extend=` on a **keyed instance element**, also when that is the root, emits an
    `extend_disposition`:
    `extend="narrow"` or `extend="wide"`; any other value is a loud parse
    error. Only the attribute is grammar: a child element named `extend` is read
    like any other element.
  The chain walker caps the depth at `inherit_policy::depth_cap` (default 16)
  and consults `inherit_policy::admissibility` for each parent before pulling it.

A host usually does not construct it at the call site of `load_config`: it hands a
factory to `load_options::make_document` that builds one per requested path:

```cpp
auto make = [](const std::string &path) -> nucleus::source_handle {
    return nucleus::source_handle(
        nucleus::xml_source::from(nucleus::xml_source_options::of_file(path)));
};
```

See [`examples/xml/xml.cpp`](../examples/xml/xml.cpp),
[`examples/schema/strains.cpp`](../examples/schema/strains.cpp), and
[`tests/config_source/inherit_chain_test.cpp`](../tests/config_source/inherit_chain_test.cpp).

### Well-formedness and discovery stances

These edge behaviors are deliberate:

- **A reference names a character, or the document is refused.** In text and in attribute
  values every `&` starts one of the five entities that XML predefines (`&amp;`, `&lt;`,
  `&gt;`, `&quot;`, `&apos;`) or a numeric reference to a character that
  [XML 1.0](https://www.w3.org/TR/xml/#charsets) allows. Anything else returns
  `errc::malformed_source` with the place of the `&`: a bare `&`, `&#;`, `&#0;`, and a
  reference to any other entity, also to one that the document's own DTD declares.
  Entities are never expanded and nothing external is ever fetched, so a document cannot
  read a file or a URL through an entity. A document that declares entities and does not
  refer to them loads. Write a literal `&` as `&amp;`; in a CDATA section, a comment or a
  processing instruction it is plain text.
- **White space alone is part of a value between two of its pieces, and formatting at its
  ends.** Comments and processing instructions split a value into pieces, and so does a
  CDATA section. White space alone between two pieces is kept, so `x<!-- c --> <!-- d -->y`
  loads as `x y`. White space alone before the first and behind the last piece is dropped
  without an error, so `<host>   </host>` is the empty string and `<host> <!-- c -->x</host>`
  is `x`. A CDATA section, also an empty one, and a reference such as `&#32;` are pieces,
  so white space written that way is always kept.
- **Some departures from XML load.** None of them hides content. The reader accepts:
  - `]]>` in text;
  - a declaration that lacks a part or a quotation mark, or gives an unknown version, such as
    `<?xml?>`, `<?xml version="2.0"?>` or `<?xml encoding=latin1?>`, and in a document of ASCII
    alone, or in UTF-16 or UTF-32, any malformed one at the start that holds no `<` or `>`;
  - a declaration behind white space, whose encoding counts;
  - a DOCTYPE behind the root element, a second one, one without a name, and one whose
    declarations are malformed in another way than those below;
  - a reference in a literal of a DOCTYPE, such as `<!ENTITY n "&#0;">`,
    `<!ENTITY n "a & b">` or `<!ENTITY n "%d;">`, which is not judged;
  - a name with a character above U+007F that XML does not allow in names, such as U+00D7.
- **Markup that could hide content is refused.** A slip in it would make the reader take the
  elements or declarations behind it for a part of it, so each of these returns
  `errc::malformed_source` with its place:
  - `--` inside a comment, because a comment that ends in `->` reaches to the end of the next one;
  - a processing instruction without a name, such as `<?-- a -->`, or without white space or `?>`
    behind it, such as `<?note>` or `<?xmlversion="1.0"?>`, and a `<` or `>` inside the XML
    declaration, because either would reach to the next `?>`;
  - a raw `<` in the value of an attribute, because a value without its closing quotation mark
    reaches to the next one; write `&lt;`;
  - in a DOCTYPE, a declaration other than `<!ELEMENT`, `<!ENTITY` and `<!NOTATION`, such as the
    misspelled `<!attlist`, text between the declarations, such as `% d;` for `%d;`, markup
    inside a declaration, a quotation mark where XML allows no literal, as in
    `<!ENTITY n "a"">`, and text behind a literal, as in `<!ENTITY n "a"b>`.

  Text that XML allows is taken as it is written: `<?note x><host>a</host><?q?>` is one
  processing instruction, and `<!ENTITY n "<!ATTLIST server host CDATA 'a'>">` one literal.
- **Extension matching is case-sensitive.** A parser registered for `.xml`
  does not match a file named `config.XML`. On case-insensitive filesystems
  (Windows, default macOS) the on-disk name and the registered extension can
  differ in case and silently fail to pair. Normalization to a single case is
  deferred; register the exact case a host expects to encounter.
- **A discovery filesystem error reads as absent.** When probing a candidate
  path, a filesystem error (for example permission-denied) is treated the same
  as the file not existing: the candidate is skipped, not surfaced as an error.
  Discovery reports what it could positively confirm as a regular file.

---

<a id="env_source"></a>
## `env_source` — a flat source

`#include "nucleus/env/env_source.h"` · target `nucleus::env`

The minimal source: a flat `(path → value)` table the host populates. It is
deliberately honest — its capability descriptor is **empty**, which is what lets
it exercise the gate's degradation and refusal paths (ask a schema with nesting
for an env-only stack and the auto-gate refuses; see
[`examples/sources/capability_gating.cpp`](../examples/sources/capability_gating.cpp)). The
core never reads the process environment; the host decides which variable maps
to which key path.

```cpp
env_source();
explicit env_source(std::vector<std::pair<std::string, std::string>> entries);
env_source &set(std::string path, std::string text);   // fluent

static capability_descriptor descriptor();              // empty
static capability_descriptor capabilities();             // == descriptor()
config_source_result pull();                      // owned values, no retained buffer
```

Because its values are owned, `pull()` pins no buffer. This is the template for
any in-memory source.

```cpp
nucleus::env_source values;
values.set("service/region", "eu-west").set("service/tier", "gold");
```

See [`examples/sources/env.cpp`](../examples/sources/env.cpp).

---

<a id="argv_source"></a>
## `argv_source` — the CLI-flag source

`#include "nucleus/argv/argv_source.h"` · target `nucleus::argv`

Consumes raw argv tokens and maps `--a-b-c=v` onto the key path `a/b/c` via the
[`cli_surface`](api-extending.md#transforms) bijection. The flag delimiter is `-`
by default; `cli_delimiter::parse` validates every other choice against the
[delimiter grammar](cli-grammar.md#delimiter-grammar). `pull()` runs in two
stages: the pure syntactic mapping, then an optional schema-validation pass
driven by a recognizer.

```cpp
enum class unknown_key_policy { strict, lenient };
// key_recognizer = std::function<bool(const key_path &)>  ("nucleus/config_source/argv/key_recognizer.h")

argv_source();
explicit argv_source(std::vector<std::string> args);
argv_source &recognize_with(key_recognizer recognizer);   // which keys are admissible
argv_source &delimit_with(cli_delimiter delimiter);        // flag delimiter, default "-"
argv_source &anchor_at(key_path anchor);                   // fixed path prefix, default none
std::size_t anchor_depth() const;                          // how many segments the anchor has
argv_source &policy(unknown_key_policy policy);            // strict (default) | lenient
argv_source &log_to(log_sink &sink);

static capability_descriptor descriptor();                 // { nesting, duplicate_keys }
static capability_descriptor capabilities();
config_source_result pull();                        // owned values
```

- With no recognizer, every syntactically valid flag is accepted.
- With a recognizer, an unrecognized flag is an **error** under `strict` and is
  **stored with a warn-level message** under `lenient`.
- `nucleus::recognizer_of(space)` derives the recognizer from a sealed space's
  schema surface, which is how argv stays schema-coupled:

```cpp
nucleus::argv_source argv(std::vector<std::string>{"--server-port=8080"});
argv.recognize_with(nucleus::recognizer_of(space));
```

- A custom delimiter changes the whole flag grammar at once; the argv emitter and
  `generate_completion` accept the same `cli_delimiter`, so the projected surface
  and the parsed surface cannot drift:

```cpp
auto delim = nucleus::cli_delimiter::parse("__").value();
nucleus::argv_source argv(std::vector<std::string>{"--server__port=8080"});
argv.delimit_with(delim);
```

- An anchor makes EVERY flag relative to a fixed path prefix, so a keyspace under
  one never-changing root drops it from the whole flag surface (`--host=x` →
  `server/host`). The recognizer still sees the full path, and the emitter and
  `generate_completion` accept the same anchor — keys outside it are not
  addressable in the anchored grammar and are skipped. An ordinal in the anchor names an
  instance that exists, so beneath `cluster/node[0]` a flag
  [overrides one field](cli-grammar.md#ordinal-segment-rule--repeated-containers) of it.
  Write that ordinal in brackets: the source reads `cluster/node/0` too, but the emitter and
  `generate_completion` find nothing beneath it:

```cpp
nucleus::argv_source argv(std::vector<std::string>{"--host=edge"});
argv.anchor_at(nucleus::key_path::parse("server").value());
```

Its capability descriptor is `{ nesting, duplicate_keys }`, on runtime_source's
rationale: the bijection genuinely addresses nested paths, and repeating a flag
(`--tag=a --tag=b`) is the CLI idiom for collections — occurrences compose into
one ordered collection. So a nested schema loads from argv alone. Not
`typed_scalars`: flag values are text, so typing degrades softly. See
[`examples/cli/argv.cpp`](../examples/cli/argv.cpp),
[`examples/cli/argv_recognizer.cpp`](../examples/cli/argv_recognizer.cpp),
[`examples/cli/argv_delimiter.cpp`](../examples/cli/argv_delimiter.cpp), and
[`examples/basics/logging.cpp`](../examples/basics/logging.cpp).

---

<a id="runtime_source"></a>
## `runtime_source` — the programmatic source

`#include "nucleus/runtime/runtime_source.h"` · target `nucleus::runtime`

A first-class in-memory source: a host builds configuration directly via
`.set(path, value)` with no document at all — embedding code, generated config,
tests, defaults layers.

```cpp
runtime_source();
explicit runtime_source(std::vector<std::pair<std::string, std::string>> entries);
runtime_source &set(std::string path, std::string text);   // fluent

static capability_descriptor capabilities();   // { nesting, duplicate_keys, typed_scalars }
config_source_result pull();            // owned values
```

It emits flat `(path → value)` entries exactly like `env_source`, but declares
`{ nesting, duplicate_keys, typed_scalars }` — a host-built source genuinely
can carry nested, repeated, and typed data, so the auto-gate admits a
nested/typed schema fed programmatically. This is the difference between the
two flat in-memory sources: same fold result, different gate-visible honesty.
The declared descriptor travels on every emitted entry, so the gate's admit
decision and the fold's per-entry checks can never disagree: two `.set()` calls
on a repeated path compose into a collection instead of failing as a
flat-source violation.

```cpp
nucleus::runtime_source defaults;
defaults.set("server/host", "localhost").set("server/port", "8080");
```

It is not synchronized: confine one instance to a single thread, or finish
building it before sharing it. Concurrent `set()`/`pull()` on the same instance
is a data race on its entries.

See [`examples/composition/source_stack.cpp`](../examples/composition/source_stack.cpp) and
[`examples/composition/reusable_space.cpp`](../examples/composition/reusable_space.cpp).

---

<a id="emitters"></a>
## The emitters: `config_emitter` realizations

Each format module ships the output pair as free functions in its own
namespace, plus a `struct emitter` whose members forward to them so the module
satisfies the [`config_emitter`](api-using.md#emit) concept by type as well as
by call surface. `render_template` and `render_document` return an owned
`expected<std::string, error>` and define the primitive contract. The argv pair
takes an optional `cli_delimiter`, `key_path` anchor and `space_name`
(`argv::emitter` carries those three as its only state), all of which must match
the `argv_source` it round-trips with. The space name is rendered into the flag
prefix `--<space_name><delimiter>`, so a `space_name` carrying `=`, a carriage
return (CR) or a line feed (LF) is rejected as `errc::malformed_source` while
rendering, before any byte reaches the destination. So is a key whose flag
[does not read back as that key](cli-grammar.md#delimiter-grammar) under the given
delimiter and space name. Every format also refuses a value that holds the
[opening of a token](api-using.md#emit), `${`, which a load would expand, and the flat
formats refuse a key that holds one.

The `emit_*` conveniences render completely before attempting delivery through
the shared adapter, so a render rejection is returned before the destination is
inspected at all. The delivery contract itself — stream-buffer acceptance, no
flush, no rollback — is stated in
[Emitting: templates and documents](api-using.md#emit).

| Header | Owned renderers | Checked delivery | Rendering |
|--------|-----------------|------------------|-----------|
| `"nucleus/xml/xml_emitter.h"`   | `nucleus::xml::render_template` / `render_document`   | `emit_template` / `emit_document` | nested XML; anchor-path nesting; registered elements and paths declared with `register_schema`, in documents and in the template; constrained leaves annotated with their allowed set; a repeated path keeps all its values as sibling elements; empty container elements that the load saw; one root element, which a space name gives where the content does not |
| `"nucleus/env/env_emitter.h"`   | `nucleus::env::render_template` / `render_document`   | `emit_template` / `emit_document` | flat `KEY=value` lines, one per resolved value; the template emits one blank `KEY=` per declared leaf with an `# allowed: a\|b\|c` annotation on constrained leaves |
| `"nucleus/argv/argv_emitter.h"` | `nucleus::argv::render_template` / `render_document`  | `emit_template` / `emit_document` | flat `--KEY=value` lines: the key joined by the `cli_delimiter` (default `-`), the exact flags `argv_source` parses back |

`render_template` projects a **sealed space's declared schema** into a blank
document template; `render_document` projects a **resolved configuration** into
a populated one, with the key of a selected instance also where no source wrote
[its key field](cli-grammar.md#flat-replay-and-repeated-anchors). Beneath an anchor the argv
template lists the registered elements among the fields that
[completion offers there](cli-grammar.md#ordinal-segment-rule--repeated-containers), so none
where the anchor leaves out an ordinal above its last segment that a flag would need. A repeated
path emits one entry per value in numeric ordinal order in every format. The flat formats preserve concrete ordinals as overlays;
their spelling is defined only by
[CLI Grammar and Multi-Space Addressing](cli-grammar.md#ordinal-segment-rule--repeated-containers).

```cpp
auto owned = nucleus::xml::render_document(config, space);
if(!owned)
    return 1;

std::ofstream file("config.xml");
auto delivered = nucleus::xml::emit_document(config, space, file);
if(!delivered)
    return 1;
```

The XML call above is schema-aware and validates the complete subtree against
the sealed space, the text of the primary key included. The key is written as an
attribute, or as a child element where its name is `inherit` or `extend`, since the reader
takes those two attributes as inheritance grammar. A carriage return goes out as `&#13;`
in XML and is refused by the flat formats. Explicit `render_document_schema_blind` and
`emit_document_schema_blind` operations expose the weaker config-only path. They refuse
every ordinal in a configuration loaded in a space that declares no path, which argv writes in
[brackets](cli-grammar.md#flat-replay-and-repeated-anchors).
The caller owns any subsequent flush, close, rename, or durability policy.

The runtime module ships no emitter — its "format" is C++ code. See
[`examples/xml/round_trip.cpp`](../examples/xml/round_trip.cpp) (one configuration
rendered through all three formats),
[`examples/xml/xml_persist.cpp`](../examples/xml/xml_persist.cpp), and
[`examples/xml/emit_template.cpp`](../examples/xml/emit_template.cpp).

---

<a id="log_sink_adapters"></a>
## `log_sink_f`, `log_sink_s` — log_sink adapters

`#include "nucleus/log_sink.h"` · satisfy [`log_sink`](api-extending.md#log_sink)

Two ready-made bridges so a host rarely needs to subclass `log_sink`.

```cpp
template <typename Callable> class log_sink_f final : public log_sink {
public:
    explicit log_sink_f(Callable callable);
    void log(log_level level, std::string_view message) override;  // forwards to the callable
};

class log_sink_s final : public log_sink {
public:
    explicit log_sink_s(std::ostream &stream);
    void log(log_level level, std::string_view message) override;  // writes "[level] message\n"
};
```

- `log_sink_f` wraps any callable invocable as `f(log_level, std::string_view)`
  — typically a lambda. Class template argument deduction makes
  `nucleus::log_sink_f(lambda)` work without naming the type.
- `log_sink_s` wraps an `std::ostream`, prefixing each line with its level.

```cpp
auto sink = nucleus::log_sink_f([](nucleus::log_level lvl, std::string_view msg) {
    std::cout << '[' << nucleus::to_string(lvl) << "] " << msg << '\n';
});
argv.log_to(sink);
```

See [`examples/basics/logging.cpp`](../examples/basics/logging.cpp).
