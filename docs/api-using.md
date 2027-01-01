# Types you use

The host-side vocabulary: the types a program instantiates, passes in, and reads
back. None of these requires subclassing. For the seams a host extends, see
[Seams you extend](api-extending.md).

## Contents

- [The lifecycle at a glance](#lifecycle)
- [`config_space_builder` — registration](#builder)
- [Declaring a schema: `schema_element`, `anchor`, free factories](#schema)
- [Typed fields: `typed_element<T>`, `register_converter`](#typed)
- [Keying model: primary key, uniqueness, strains](#keying)
- [Tree references and pkey shortcuts](#tree-references)
- [`config_space` — the sealed space](#space)
- [Composing sources: `source_stack`](#stack)
- [`load_config()` and `load_options`](#load)
- [Capability pre-flight: `check_capabilities`](#preflight)
- [`config` — the resolved result](#configuration)
- [`config_node` — the walk API](#config_node)
- [Provenance: `origin`](#provenance)
- [`key_path` — addressing the keyspace](#key_path)
- [Emitting: templates and documents](#emit)
- [`expected<T, E>` and `error` — fallible returns](#expected)
- [`owner_token` — opaque identity](#owner_token)
- [Diagnostics: `suggest_keys`, `conflict_report`](#diagnostics)
- [Completion: `generate_completion`, `shell`](#completion)

---

<a id="lifecycle"></a>
## The lifecycle at a glance

```
config_space_builder  --register_* / install_tokenizer-->  build()
        |
        v
config_space (sealed, immutable, reusable)
        |
        v
nucleus::load_config(space, source_stack, load_options)  -->  expected<config, error>
```

A builder accepts registrations and `build()` seals it into an immutable
`config_space`. The free function `nucleus::load_config` folds an explicitly
composed `source_stack` against the sealed space and yields an immutable
`config`. The space is never modified by a load, so one space serves many
loads — even concurrently (see [`examples/composition/reusable_space.cpp`](../examples/composition/reusable_space.cpp)).
The stack is borrowed by the load, not consumed, so one stack serves many loads
too. Every fallible step reports a typed [`error`](#expected): an `errc` code a
program branches on plus a human-readable message.

---

<a id="builder"></a>
## `config_space_builder` — registration

`#include "nucleus/config_space.h"`

The mutable front end. It owns the schema, tokenizer, and converter registries
plus the host registration policy and the claim/conflict ledger. Move-only.

```cpp
config_space_builder builder;

registration_result register_element(schema_element element, owner_token owner = {});
registration_result register_schema(std::string key_path, owner_token owner = {});
registration_result register_tokenizer(std::string name, owner_token owner = {});
registration_result install_tokenizer(tokenizer tok, owner_token owner = {});
registration_result register_converter(std::type_index id,
    std::function<expected<std::any, std::string>(std::string_view)> conv,
    owner_token owner = {});
template<typename T>
registration_result register_converter(/* conv */, owner_token owner = {});  // keyed by typeid(T)
registration_result set_registration_policy(std::shared_ptr<registration_policy> policy);

config_space_builder &name(std::string space_name);  // the identity each source validates at its boundary; empty = unnamed

std::size_t schema_count() const;
std::size_t tokenizer_count() const;
std::size_t converter_count() const;
std::vector<conflict_report> conflicts() const;

expected<config_space, error> build();   // seals; the builder is spent afterwards
```

- `registration_result` is `expected<void, error>`: truthy on success. On
  failure the code is `errc::rejected_registration`, `errc::malformed_source` for
  an anchor whose path is malformed, or `errc::sealed_builder`.
  The reason of a registration policy is the whole `message`, with control
  characters and line breaks shown as escapes such as `\n` or `\x1b`.
- Check each registration result: `if(!builder.register_element(...)) ...`.
- `register_schema` refuses a path that is not one or more non-empty segments
  joined by `/`, or that holds a segment breaking the
  [element-name rule](#schema) &mdash; a digit-led segment, a space, any of
  `` !"#$%&'()*:;<>?[\]`{|}~ ``, or a control character (a C0 byte, DEL, C1
  control or Unicode Bidi_Control code point) &mdash; with
  `errc::rejected_registration`, quoting the refused path and segment with each
  such control character written as an escape such as `\x1b` and everything else,
  UTF-8 letters and backslashes included, as it is.
- Every registration carries an opaque `owner_token` and, unless the seal or a
  reserved tree-tokenizer category refuses it first, is offered to the
  [registration policy](api-extending.md#registration_policy).
- After `build()`, every `register_*` / `install_*` call is a loud state-machine
  error (`errc::sealed_builder`), never a silent no-op.
- A second `build()` reports `errc::sealed_builder` through the value it returns.
  `name()` on a spent builder still returns the builder, so a chain compiles; the
  refusal is recorded as a `conflict_report` and read back through `conflicts()`,
  which accumulates, so a later refusal never displaces an earlier one.
- A moved-from builder is consumed the same way: every `register_*` /
  `install_*` call, `set_registration_policy` and `build()` returns
  `errc::sealed_builder` with a message saying the builder was moved from, in
  debug and release builds alike. Its counts are 0, `conflicts()` is empty and
  `name()` returns the builder without recording anything. Assigning a fresh
  builder to it makes it usable again.

See [`examples/basics/quickstart.cpp`](../examples/basics/quickstart.cpp).

---

<a id="schema"></a>
## Declaring a schema

`#include "nucleus/schema/schema.h"` and `"nucleus/schema/anchor.h"`

The schema is the authority over what keys may exist. A `schema_element` is one
declared node; free factory functions build the kinds fluently:

```cpp
schema_element element(std::string name, anchor at);
schema_element required_element(std::string name, anchor at);
schema_element identity_element(std::string name, anchor at);
schema_element primary_key_element(std::string name, anchor at);   // alias for identity_element
schema_element unique_element(std::string name, anchor at);
schema_element repeated_element(std::string name, anchor at);
schema_element enum_element(std::string name, anchor at, std::vector<std::string> values);

// In "nucleus/schema/converters.h":
template<typename T> schema_element typed_element(std::string name, anchor at);  // built-in scalar converter
template<typename T> schema_element typed_element(std::string name, anchor at,
    std::function<expected<std::any, std::string>(std::string_view)> conv);
template<typename T> schema_element repeated_typed_element(std::string name, anchor at /*, conv */);
template<typename T> schema_element registered_element(std::string name, anchor at);  // converter from the registry
```

The underlying struct exposes the independent axes the factories set:

```cpp
struct schema_element {
    std::string name;                        // the leaf segment
    anchor at = anchor::root();              // where it attaches
    bool required = false;                   // must carry a value at load
    bool identity = false;                   // the parent container's primary key / slice selector
    bool unique = false;                     // value distinct across instances, see the keying model
    bool repeated = false;                   // N instances each occupy a distinct ordinal slot
    std::vector<std::string> allowed_values; // closed set; empty = unconstrained
    // plus the typed seam: converter, type_identity (set by typed_element<T>)
    key_path declared_path() const;          // anchor path + name
    key_path container() const;              // the parent path
    bool enforces_uniqueness() const;           // identity || unique
};
```

An element name is one path segment — non-empty, with no `/` — that does
not open with a digit and carries no space, none of `` !"#$%&'()*:;<>?[\]`{|}~ ``, and
no control character: no C0 byte, DEL, C1 control or Unicode Bidi_Control code point.
An allowed value carries no control character of those classes either, newline, tab
and NUL included, but may hold spaces, shell metacharacters and non-ASCII prose.
`register_element` refuses an element that breaks either rule with
`errc::rejected_registration`, quoting the refused name or value with each control
character of those classes written as an escape such as `\x1b` and everything else,
UTF-8 letters and backslashes included, as it is.

### `anchor` — where an element attaches

`anchor::root()` introduces a top-level node; `anchor::keyspace(path)` attaches
under an already-declared node. Referential integrity is enforced at attach
time. At load, the schema rejects undeclared keys (with a nearest-key
suggestion), missing `required` fields, and values outside an `enum_element`'s
`allowed_values`. The path of every entry is checked when it arrives, from every
source and whether or not the entry would reach the result: a misspelled key
refuses the load in an instance that is not selected too. A container carries no
value of its own, so a value on a path with declared children, the empty string
included, is refused as well. `required` and `allowed_values` are checked on the
resolved configuration. A `required` field is checked on every instance of the
innermost container, at or above it, that is repeated or holds the primary key,
and once when there is no such container. Without any instance a required
`cluster/server/port` is missing when `server` holds the primary key, and is not
asked for when `server` is repeated. A space whose schema declares no elements
and no paths applies no content gate — an empty schema is not a claim that nothing
is allowed. One path declared with `register_schema` is enough to have the gate.

```cpp
if(!builder.register_element(nucleus::element("server", nucleus::anchor::root())))
    return 1;
if(!builder.register_element(
    nucleus::required_element("host", nucleus::anchor::keyspace("server"))))
    return 1;
if(!builder.register_element(
    nucleus::enum_element("mode", nucleus::anchor::keyspace("server"),
                          {"http", "https"})))
    return 1;
```

See [`examples/schema/schema.cpp`](../examples/schema/schema.cpp).

### Repeated elements

`repeated` is legal on **any** element — leaf or container. N sibling instances
each occupy a distinct zero-based ordinal slot in the resolved keyspace:

- **Repeated leaf** — instances are scalars: `config/tags[0]`, `config/tags[1]`.
- **Repeated container** — instances are indexed subtrees: `cluster/node[0]/port`,
  `cluster/node[1]/port`.
- **Nested repetition** — composes: `cluster/node[0]/route[1]/target`.

An element is a container as soon as anything is declared beneath it, whether by
`register_element` or by `register_schema`.

In a space that declares anything, an ordinal may stand only on an element registered as
repeated, or on the container that holds the [primary key](#keying). Anywhere else, such as
`config[0]/tags`, it refuses the load with `errc::schema_violation`. A path declared with
`register_schema` alone is not repeated.

Ordinals are zero-based and assigned in document order. Replacement across
layers is per concrete instance: a higher-precedence source layer replaces each
instance it addresses — wholly, never field by field — and leaves instances it
does not address in place. A two-instance layer over a three-instance base
therefore resolves to three instances. Under nested repetition the unit is the
innermost instance the addressed path names: a layer setting
`cluster/node[1]/route[0]/target` replaces `route[0]` wholly and leaves both
`route[1]` and the rest of `node[1]` in place, whereas a layer setting
`cluster/node[1]/port` replaces `node[1]` wholly, nested routes included.
The rule holds when the routes are merged by key: a layer setting only
`cluster/node[1]/route[0]/target` merges the routes by their mode and keeps the
rest of `node[1]`, whereas a layer setting `cluster/node[1]/port` replaces
`node[1]` with its routes and keeps only the routes it supplies itself.

A repeated leaf is replaced as a whole list by a layer that writes it without ordinals, or
with ordinals that run from `0` without a gap: over `config/tags=a, config/tags=b`, a higher
layer's `config/tags=z` leaves the one tag `z`, and so does `config/tags[0]=z`. Any other set
of ordinals addresses single elements: `config/tags[1]=z` gives `a` and `z`. A layer that
writes one list in both forms is refused with `errc::layering_violation`. See
[the merge modes](keyed-composition.md#the-three-modes).

The rule holds inside a selected instance too. With `a` selected, a higher layer that
gives `cluster/server/route[0]/method=patch` over
`cluster/server/a/route[0]/{port=80, method=get}` leaves `route[0]` with the method
alone. Only a command-line flag with a plain ordinal,
`--cluster-server-route-0-method=patch`, changes one field and keeps the others.
`extend=` may not target a repeated container (`errc::layering_violation`).
`repeated` requires no `identity` or `unique` declaration: the three axes are
orthogonal — `repeated` governs placement, `identity` governs strain selection,
and `unique` governs value validation. An element cannot be both `repeated` and
`unique`.

```cpp
// Repeated container: each <node> becomes an indexed subtree.
if(!builder.register_element(
    nucleus::repeated_element("node", nucleus::anchor::keyspace("cluster"))))
    return 1;
if(!builder.register_element(
    nucleus::element("port", nucleus::anchor::keyspace("cluster/node"))))
    return 1;
```

Feeding a repeated element requires a source layer with the `duplicate_keys`
capability (XML, argv, or the runtime source).

**Indexed FQN addressing.** The resolved keyspace stores indexed scalars
(`cluster/node[0]/port`, `cluster/node[1]/port`). Access rules:

| Call | Behavior |
|------|----------|
| `cfg.get("cluster/node[0]/port")` | returns the scalar at that exact ordinal |
| `cfg.get("cluster/node/port")` | returns `nullopt` (unindexed crossing) |
| `cfg.get_as<T>("cluster/node[0]/port")` | returns `expected<T, error>` at that ordinal |
| `cfg.get_as<T>("cluster/node/port")` | returns `errc::index_required` naming the container and instance count |
| `cfg.get_all("cluster/node/port")` | gathers across all omitted ordinal dimensions in complete numeric tuple order |
| `cfg.get_all_as<T>("cluster/node/port")` | typed gather with the same matching and ordering contract |

For raw and typed gathers, each specified ordinal is exact and each omitted
ordinal spans every concrete instance. Results compare the complete ordinal
tuple lexicographically, using numeric order at each repeated segment. For
example, `cluster/node[2]/route[2]/port` precedes
`cluster/node[2]/route[10]/port`, and every result under `node[2]` precedes
every result under `node[10]`.

CLI flags address nested instances with one plain ordinal segment per repeated
dimension. From argv alone such a segment overrides one field of an instance that exists;
from any other source `cluster/node/0/port` replaces or adds the instance as
`cluster/node[0]/port` does (see
[CLI Grammar](cli-grammar.md#ordinal-segment-rule--repeated-containers)). An ordinal in
the anchor of an argv source counts as a plain one. Within one
argv source, two assignments to the same concrete path have the same rank and the later
token wins. Reversing the tokens reverses the winner. This does not weaken source-stack
precedence: a lower-rank assignment cannot replace a value supplied by a higher-rank source.

```text
--cluster-node-0-route-2-port=9002
--cluster-node-0-route-2-port=8002
```

In that order, `cluster/node[0]/route[2]/port` resolves to `8002`; reversing
the two tokens resolves it to `9002`.

`get_all` skips instances that lack the sub-path; use `get_all_as` for typed
values. The `config_node` cursor (see [`config_node`](#config_node)) is the
correlation tool when per-instance structure matters.

See [`examples/basics/quickstart.cpp`](../examples/basics/quickstart.cpp) and
[`examples/xml/round_trip.cpp`](../examples/xml/round_trip.cpp).

---

<a id="typed"></a>
## Typed fields: `typed_element<T>`, `register_converter`

`#include "nucleus/schema/converters.h"`

`typed_element<T>` attaches a converter and a type identity to a
`schema_element`; the element is otherwise identical to `element()`.

- `typed_element<T>(name, at)` uses the built-in scalar converter for `T`. Built-in
  converters exist for exactly: `int8_t`, `int16_t`, `int32_t`, `int64_t`,
  `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t`, `float`, `double`, `bool`,
  `char`, `std::string`. Any other type is a compile-time error.
- `typed_element<T>(name, at, conv)` accepts a host converter of type
  `std::function<expected<std::any, std::string>(std::string_view)>`. The
  converter must not throw; return `unexpected(reason)` for any conversion
  error, and wrap exactly a `T` in the returned `std::any`.
- `registered_element<T>(name, at)` declares only the type identity; the
  converter is looked up at load in the builder's converter registry, populated
  via `config_space_builder::register_converter<T>(conv)`. A per-element
  converter overrides the registry's.
- `make_scalar_converter<T>()` is public so a host can compose the built-in
  parsing with extra validation.

Declaring a type is a content contract: every declared path that survives
slicing is converted at the load boundary, and a conversion failure fails the
load loudly (`errc::failed_conversion`), naming the path, the converter's
reason, and the winning layer's label. Absent paths are skipped (absence is
`required`'s concern, not the converter's).

```cpp
if(!builder.register_element(
    nucleus::typed_element<vec3>("pos", nucleus::anchor::keyspace("body"), make_vec3_converter())))
    return 1;
if(!builder.register_element(
    nucleus::typed_element<int32_t>("mass", nucleus::anchor::keyspace("body"))))
    return 1;
// ... load ...
auto pos  = config.get_as<vec3>("body/pos");
auto mass = config.get_as<int32_t>("body/mass");
```

The stored type must equal the type requested from `get_as<T>` outright —
`type_index` equality, no widening, no coercion. Storing `int32_t` and reading
`int64_t` is a type mismatch. A complete custom-converter registration and typed
read-back is in [`examples/schema/typed.cpp`](../examples/schema/typed.cpp).

---

<a id="keying"></a>
## Keying model: primary key, uniqueness, strains

Marking an element with `identity` (via `primary_key_element`) makes its parent
container repeatable: multiple instances ("strains") can coexist in one
document, each distinguished by a distinct primary-key value. Exactly one
primary-key element is allowed per configuration space.

`unique_element` constrains sibling values to be distinct without taking on the
selector role; many unique fields may coexist per container. A primary key is
implicitly unique: two instances [named by ordinal](#ordinal-instances) with one key
value refuse the load with `errc::schema_violation`, and an empty key value is refused
as well.

A unique value is compared between the instances of the innermost container, at or above
the field, that is repeated or holds the primary key; plain containers in between do not
matter. The instances of a repeated container compete only within one instance of the
repeated or keyed container around them: two nodes may each have a route on port 8080, two
routes of one node may not. Every keyed instance is compared, so a value shared with an
unselected instance refuses the load too. When no such container exists the value can never
be compared, and `build()` refuses the schema with `errc::rejected_registration` and leaves
the builder usable.

A value that holds a tree reference is compared as it resolves. In a keyed instance the
reference reads what that instance would load if it were selected: two servers that both
hold `${rel:host}` load when their hosts differ, and one that holds it beside the value it
resolves to is refused. Only the selected instance has to resolve: a value of another one
that does not is left out of the comparison, and a document that the scope policy keeps out
of the selected instance counts for no other one in which its key field does not resolve. A
tree tokenizer that you install is not called for the others either. Its token stays text, so
two values that were written alike and differ in nothing else count as equal, and any other
pair does not. A document that the policy keeps out and whose key field holds such a token
counts for no other instance, so a duplicate that it brings about there can load. A value of a
keyed instance whose references copy more than 1 MiB of text in all is not compared either, that
of the selected instance included, so a duplicate among such values loads.

The value compared is the one that loads. Where a later source's content that names no
instance replaces an instance's own value, the replacing value is compared in its place,
resolved in that instance, whether either value is a literal or a reference. Beneath
`cluster/server/user=2`, `cluster/server/a/user=1` and `cluster/server/b/user=2` refuse the
load, since both servers load `2`. Content in an earlier source, or content that the scope
policy keeps out, replaces nothing. A value of the instance's own that the scope policy
keeps out is not compared either; the value that the scope admits in its place is. Under the
default policy, `cluster/server/a/user=1` and `cluster/server/b/user=1` followed by a later
source's `cluster/server/b/user=2` refuse the load: the later value is written above the
layer that introduced `b`, so both servers load `1`. An instance that states no value of its
own, or whose own values the scope all keeps out, is not compared, even where it inherits
one.

When a layer gives the key field without naming an instance, `cluster/server/name=a`, what
else it gives without one counts for `a` alone. So does what it gives beside a reference that
resolves to `a`, `cluster/server/name=${abs:cluster/label}` with `cluster/label=a`. The same
holds for a document that the scope policy keeps out of the selected instance. Its key field is
read in each other instance: beside `cluster/server/name=${rel:port}` a value counts for `b`
where the port of `b` is `b`.

The primary key carries a value, so nothing can be declared beneath it, and an element
that already has a child cannot become the primary key. Either registration returns
`errc::rejected_registration`.

A `unique` element carries a value as well, since a container has none to compare. Nothing
can be declared beneath it, and an element that already has a child cannot become unique;
either registration returns `errc::rejected_registration`. Put `unique` on the field beneath
that carries the value, `cluster/server/auth/user` instead of `cluster/server/auth`.

A primary-key value names one path segment. A value that holds a `/`, equals a
declared child of its container (`port` in `cluster/server`), is shaped like an
ordinal (`x[0]`) or is empty refuses the load with `errc::schema_violation`, from every
source: an empty value names no instance, whether a runtime, environment or argv source
gives `cluster/server/name=` or a document gives `<server name="">`. A
key written in the path has to agree with the key field: `cluster/server/a/name=a`
loads, `cluster/server/a/name=b` is refused with the same code, naming both. Every entry
a source emits is checked after token expansion, in unselected instances too. A value
that still holds a tree reference, such as `${rel:port}`, is checked after the reference
is resolved, so one in an instance that is not selected, or in a value a higher layer
replaces, is not checked. The key field described next is compared even where it is replaced.

A key field without an instance in its path, `cluster/server/name`, has to name the
selected instance. `cluster/server/name=a` with `a` selected loads, and an instance that
writes the field itself keeps its own value and origin. Any other name that the scope
policy admits refuses the load with `errc::layering_violation`, in whichever layer it
stands; the last write of a layer counts. A layer that names one instance this way gives the
others nothing.

Where this field or the name of the instance holds a reference, the two are compared once both
are resolved, again in whichever layer the field stands. Over
`<server name="${rel:host}"><host>web</host></server>`, `cluster/server/name=web` loads, and
over `cluster/server/a/name=a` so does `cluster/server/name=${rel:host}` when the host is `a`.
A different name is refused with `errc::layering_violation` where the instance writes the field
itself, and with `errc::schema_violation` where only its path names it. A field that does not
resolve refuses the load with `errc::unresolved_token`. So does a name that only a path gives,
as in `cluster/server/${rel:port}/host`, when there is such a field to compare it with.

Anonymous instances (no primary-key value) are templates: they compose in
document order and are inherited by all named instances. The combination goes down to
fields at any depth, so `<server><tls><cert>c</cert></tls></server>` beside
`<server><tls><key>k</key></tls></server>` gives one `tls` with both. A value may stand in
only one of the anonymous instances of a document. A field given twice is refused with
`errc::malformed_source`, also when the two values are equal or a named instance overrides
them, and the message names both places:
`'cluster/server/port' is given twice, at line 2, column 9 and line 3, column 9`. The
ordinals of repeated elements continue from one anonymous instance to the next.

An undeclared element beneath an anonymous instance is read as a key, so
`<server><a><port>2</port></a></server>` gives the port of the instance `a`. Beside a
`<server name="a">` that gives no port, both load as one instance. If it gives one too, the
value stands twice, and the document is refused in the same way, whichever of the two comes
first: `'cluster/server/a/port' is given twice, at line 1, column 27 and line 1, column 61`.
A field of the template is not such a value: `<server><port>1</port></server>` beside it still
loads.

A plain field of the named instance wins over the inherited one. Of a repeated container,
inheritance fills in whole instances, never fields within one, and of a repeated leaf the
whole list. If the instance gives [single elements](keyed-composition.md#the-three-modes)
of the list by their ordinals, it inherits the others:

```xml
<server><route><port>80</port></route><route><port>443</port></route></server>
<server name="a"><route><method>get</method></route></server>
```

With `a` selected, `route[0]` holds the method `get` alone and `route[1]` holds the
inherited port `443`. An empty element of the anonymous `route[0]` goes with it. In a
collection merged by key the two sides are
[merged by their keys](keyed-composition.md#interactions) instead of by ordinal.

A flat layer (argv, environment, runtime) has no templates for an instance named by its key
([by ordinal](#ordinal-instances) it does). When it names the selected
instance in one entry and leaves the key out in another, both entries describe that one
instance: `cluster/server/a/route[0]/port=1` with `cluster/server/route[0]/method=x` is
one route with both fields, and it replaces the route of a lower layer whole. The same
field of a repeated instance, or the same leaf list, given in both forms in one flat
layer refuses the load with `errc::layering_violation` where the selected instance would
load both. One layer may therefore pass with one selection and fail with another:
`cluster/server/b/route[0]/port=1` with `cluster/server/route[0]/port=2` is refused when `b`
is selected, and `a` loads the port `2`. The refusal also falls away when a higher layer
replaces that route or list, or the scope policy keeps one of the two values out. Two different
identifiers for one element of a collection merged by key stay refused. A command-line flag
replaces a list by giving it whole, with a plain ordinal as well:
`--cluster-server-node-0-tag[0]=z`. What flags do to other lists has no part in it. A field
outside any repeated instance keeps the value that names the instance:
`cluster/server/a/port=1` with `cluster/server/port=2` loads `1`. Which sources
count as documents is described under [Optional affordances](api-extending.md#affordances).

Resolution always strips the transient key segment: the resolved keyspace
contains `cluster/server/port`, never `cluster/server/primary/port`. The
primary-key value names which instance was selected, not a permanent path
segment. Exactly one segment beneath a keyed container is read as the key, and
only where the schema declares no such child: in `cluster/server/primary/port`
the key is `primary`, while `cluster/server/port` has none. A second undeclared
segment is not a key, so `cluster/server/primary/prot` and
`cluster/server/primary/extra/port` are undeclared and refuse the load, whichever
instance is selected.

<a id="ordinal-instances"></a>
A flat source may name the instances by ordinal instead: `cluster/server[0]/port`,
`cluster/server[1]/port`. Then no path of the load may name one by its key, and the key field
`cluster/server/name` counts as doing so; a mix refuses the load with
`errc::schema_violation`. Nothing is selected: every instance is in the result under its
ordinal, and a selection is refused with `errc::invalid_selection`. On the command line the
bracket is written out, `--cluster-server[0]-port`, because `--cluster-server-0-port` reads
`0` as a key. A source with the [recognizer](#space) of the space takes the first and refuses
the second.

Content that names no instance, such as `cluster/server/host`, is a template here too, whatever
source gives it. Every instance named by ordinal inherits it, and it is not in the result beside
them:

- `cluster/server/host=h` with `cluster/server[0]/port=1` and `cluster/server[1]/port=2` loads
  `host=h` in both instances. The provenance of an inherited value names the source of the
  template. A `${rel:}` reference in the template reads the instance that inherits it, and a
  reference from elsewhere has to name an instance, as `cluster/server[0]/host` does.
- The own value of an instance wins within a layer and over lower layers, and a template in a
  higher layer wins over it. Nothing is selected, so no scope policy keeps either out.
- Of a repeated container an instance inherits whole instances, never fields within one, and of
  a repeated leaf the whole list. If it gives single elements of the list by their ordinals,
  it inherits the others, and a list that it gives whole replaces the inherited one:
  `cluster/server[0]/tag[0]=c` beside `cluster/server/tag=a, cluster/server/tag=b` loads `c`
  alone, and `cluster/server[0]/tag[1]=c` loads `a` and `c`. Its nodes keep their ordinals.
  A collection merged by key is [merged by its keys](keyed-composition.md#interactions).
- A command-line override of a slot, `--cluster-server-node-0-port=5`, applies in every
  instance that holds `node[0]` once it has inherited. It is refused when none does.

When nothing names an instance, the template is the content of the load and stays as written.

Constraints judge an instance named by ordinal, with what it inherits, as they judge one named
by key, with four exceptions for a `unique` value. Every instance is in the result, so two
that inherit one value are refused, where a named instance is compared only if it states a
value of its own. Since nothing is selected, every reference has to resolve, so one that does
not fails the load. A tree tokenizer that you install is called for every instance, so two
values that it resolves alike are refused even when they were written differently. And a value
is compared however much text its references copy.

Selection is a per-load parameter (`load_options::selection`, below). Rules:

- No selection and exactly one named strain present: auto-resolves to it.
- No selection and multiple named strains: loud load error listing the
  available strain names.
- Unknown selection value: loud error.
- The selection is compared with the key as written: a server named by `${rel:host}` is
  selected by that text, not by the host name that it resolves to.

Scope policy (`load_options::scope`, a `strain_scope_policy` from
`"nucleus/strain_scope.h"`) governs which entries survive after the slice step,
in terms of Ld (the layer that defined the resolved strain) and Ls (the first
layer above Ld that gives a competing strain something new):

| Policy | Effect |
|--------|--------|
| `file_level` | The entire keyspace freezes at Ld; every entry whose winning rank exceeds Ld is discarded, keyed and general alike. An entry on a path that names no instance still wins by plain precedence when a source on the stack (argv, environment, runtime) supplies it; only layers of an inheritance chain are frozen there. |
| `space_open_container_closed` | General entries compose freely from all layers; the strain's keyed entries freeze at Ld. **The default.** |
| `container_open_until_next_strain` | The strain's keyed entries compose over [Ld, Ls), up to the first layer above Ld that gives any other instance a path it did not have; general entries are unconstrained. |

A layer introduces an instance with its first entry for it, whether or not a later
layer replaced that entry. Ls is the first layer above Ld that gives any other instance
a path it did not have, whether that instance is new or not: with `a` selected, a layer
that adds `cluster/server/b/port` ends the scope of `a` even if a lower layer introduced
`b`. A layer that only replaces values that other instances held does not end it.

An excluded entry never displaces what a lower layer supplied: the instance or
value it addressed resolves as that layer left it.

Re-opening a named instance across an inheritance layer requires explicit
consent: the derived document marks the instance with an `extend` disposition
(see [Seams you extend](api-extending.md#inheritance)); re-declaring it without
`extend` is rejected as a duplicate.

```cpp
if(!builder.register_element(
    nucleus::element("server", nucleus::anchor::keyspace("cluster"))))
    return 1;
if(!builder.register_element(
    nucleus::primary_key_element("name", nucleus::anchor::keyspace("cluster/server"))))
    return 1;
if(!builder.register_element(
    nucleus::unique_element("serial", nucleus::anchor::keyspace("cluster/server"))))
    return 1;
```

See [`examples/schema/strains.cpp`](../examples/schema/strains.cpp).

---

<a id="tree-references"></a>
## Tree references and pkey shortcuts

Values may embed `${...}` tokens that are resolved at load time by pass-2 after
slicing. Three families of token exist:

### `${abs:path}` and `${rel:path}` — absolute and relative references

`${abs:cluster/port}` resolves to the value at the exact keyspace path
`cluster/port`. `${rel:./sibling}` resolves relative to the containing scope of
the value (parent path + segment), and `${rel:../other}` walks up one level
before descending. The `??` operator chains arms left-to-right; the first
present value wins; a quoted literal is the fallback floor:

```
app/label = ${abs:cluster/port ?? "8080"}
server/url = ${rel:./host}:${rel:./port}
```

`??` is valid only in a token that starts with `abs:`, `rel:` or a tree tokenizer
category. Any other token of a value whose own body carries a top-level `??` fails
the load with `errc::unresolved_token`: a first-pass token such as
`${env.NAME ?? "x"}`, one with a leading blank such as `${ abs:a ?? "x"}`, and one
whose first arm is quoted such as `${"x" ?? y}`. A `??` inside a quoted run, a
nested token or an argument list belongs to that text, not to the outer token, so
`${string.upper(value=a??b)}` yields `A??B`.

A `(` outside quotes opens such a list in any arm, a path or floor text included,
so `${abs:a/none ?? (a??b)}` yields `(a??b)`. A `(` that never closes holds the rest
of the body, every later `??` included: `${abs:a(b ?? "x"}` fails the load, since it
names the path `a(b ?? "x"`.

An arm naming a tree tokenizer with an argument list, such as
`?? server.port(x=1)`, fails the load rather than falling through. Quote floor text
that contains a dot: `?? "v1.2 (beta)"`. Without the quotes, an arm behind a `??`
that is no path is read by its dots and parentheses:

- An arm with one dot, outside quotes, with text on both sides of it and no `(`
  behind it is a tree tokenizer dispatch. It fails the load when nobody registered
  the category, as in `?? v1.2` and `?? (beta) v1.2`.
- A `(` behind the dot, both outside quotes, fails the load, whether or not a list
  follows it: `?? v1.2 (beta)`. An arm that begins with the dot is exempt, so
  `?? .5 (beta)` is text.
- If another such `(` stands before the dot, the one behind it fails the load only
  where it opens an argument list that reads up to the end of the arm, with no second
  dot in front of it: `?? (beta) v1.2 (x=1)`. Otherwise the arm is text, as in
  `?? (beta) v1.2 (x)`.
- Without a `(` behind the dot, an arm with more than one dot is text, as in
  `?? 10.0.0.1`, and so is one that begins or ends with its only dot, as in `?? .5`
  and `?? 5.`.

A dot inside a quoted run marks no dispatch: `?? 'a.b'(x)` yields the text
`'a.b'(x)`, quotes included. Beside a dot outside quotes it counts as a second one,
so `?? v1.2 'x.y'` is text.

An unquoted arm may not hold a nested `${...}`. `${abs:a/none ?? node-${abs:a/b}}`
fails the load with `errc::unresolved_token` and a message that names
`${abs:a/b}`, also when only a part of the arm is quoted, and also when an earlier
arm has a value. Quote the whole arm to use such text:
`${abs:a/none ?? "${abs:a/b}"}` yields the text `${abs:a/b}`. An `abs:` or `rel:`
path is read as written, so a nested token inside one is refused as well, in the
first arm too: `${abs:a/${abs:a/sel}}` fails the load, with or without a `??`.

The same holds for a token in the path of a key that names the selected
[instance](#keying): `cluster/server/${rel:port ?? ${rel:user}}/port=1` fails the load.
Where no entry gives the key field, a name that finds no value leaves the instance
without a name, and the load goes on. That is an absent target such as `${rel:none}`,
an empty last arm as in `${rel:none ?? }`, a field of the key's own tokenizer such as
`${server.port}`, and a tree tokenizer of the host that reports
`resolve_errc::missing_field`. Every other failure of the name fails the load with
`errc::unresolved_token`, wherever its token stands: `${rel:none}${rel:${rel:user}}` is
refused. The one exception is a text that a tree tokenizer of the host returns, in which
a token that finds no value hides a failure behind it. A path is not expanded, so a
first-pass token such as `${env.FOO}` is an unknown category there and fails it too.

See [`examples/references/tree_references.cpp`](../examples/references/tree_references.cpp) for live
demonstrations of `abs:`, `rel:`, `??`, and `${dir.path}`.

### `${node.field}` — auto-named pkey tokenizer

When a schema declares a primary-key element under a container, the engine
auto-registers a tree-access tokenizer named after the **container's tag**.
For a schema that declares:

```cpp
register_element(element("server", anchor::keyspace("cluster")));
register_element(primary_key_element("name", anchor::keyspace("cluster/server")));
register_element(element("endpoint", anchor::keyspace("cluster/server")));
```

the token `${server.name}` resolves to the **selected strain's** `name` field,
and `${server.endpoint}` resolves to its `endpoint` field. The token is
pkey-anchored: selecting "primary" does not leak "secondary"'s fields, even
when both strains exist in the same source.

- **Field surface:** only the pkey element's own sibling leaves are
  reachable via `${server.*}`. Deeper subtrees or other containers use
  `${abs:...}` or `${rel:...}`.
- **Zero-instance diagnostic:** if the schema declares the pkey element
  but no instance is in scope (optional pkey, zero strains selected),
  `${server.name}` fails with the precise message
  `"${server.name} requires a selected primary-key instance; this configuration
  has none in scope"`. The `??` operator catches this and falls through to the
  next arm.
- **Reserved-name protection:** a pkey container whose tag collides with
  a reserved category name (`env`, `string`, `abs`, `rel`, `scope`, `file`,
  `dir`, `self`) is rejected at `register_element` time with
  `errc::rejected_registration`. Rename the schema element.
- **Host shadowing:** a host that calls `install_tree_tokenizer` with the
  same category name before `build()` shadows the built-in auto-named tokenizer
  for that category (last-registration-wins). See
  [Tree-access tokenizers](api-extending.md#tree-tokenizers) for the host API.

```cpp
// The token in the source value:
//   cluster/server/primary/description = "${server.name} at ${server.endpoint}"
// After load with selection="primary":
//   cfg.get("cluster/server/description") == "primary at 10.0.0.1:9000"
```

See [`examples/tokens/pkey_tokenizer.cpp`](../examples/tokens/pkey_tokenizer.cpp).

### Multiplicity and path model

**Templating via anonymous-instance inheritance.** A config element that
carries no primary-key value is a template: it composes into all named
instances in document order. Named instances inherit the template's fields and
may override specific ones.

**`inherit=` specialization.** A derived XML document marks a named instance
with `extend` to re-open it across the inheritance chain; without `extend`, a
duplicate named instance is a layering violation.

**`<include>` composition.** Explicit composition of multiple config fragments
into one document is deferred. Use the inheritance chain
(`document_paths` + `make_document`) for multi-file loading today.

**File-relative paths via `${dir.path}`.** Each document in an inheritance
chain resolves `${dir.path}` to its own file's directory, so a base document
and a derived document each resolve to their own location. This is the safe
pattern for composing relative filesystem paths (e.g.
`${dir.path}/certs/ca.pem`). The per-source binding is demonstrated in
[`examples/references/tree_references.cpp`](../examples/references/tree_references.cpp) (see the
`dir.path` note) and proved per-file in
[`tests/xml/location_token_wiring_test.cpp`](../tests/xml/location_token_wiring_test.cpp).

---

<a id="space"></a>
## `config_space` — the sealed space

`#include "nucleus/config_space.h"`

The immutable product of `build()`. Its surface is read-only — registration on a
sealed space is impossible by construction. It is copyable (a deep copy; only the
immutable blank states are shared between spaces) and freely thread-readable:
`load_config()` borrows it by const reference.

A moved-from `config_space` reads as empty, but it cannot be loaded through:
`load_config` and `check_capabilities` return `errc::sealed_builder` with a message
saying the space was moved from. An empty schema applies no content gate, so a load
would otherwise accept every key. A copy of a moved-from space refuses the same way,
and the builder its `expand()` returns is a moved-from builder, so its `build()`
refuses too. Assigning another space to it makes it usable again. `config_space{}`
itself still loads. A move never allocates or throws.

```cpp
std::size_t schema_count() const;
std::size_t tokenizer_count() const;            // includes the auto-installed core tokenizers
std::size_t converter_count() const;
std::vector<conflict_report> conflicts() const;
std::string_view space_name() const;            // the name set via config_space_builder::name(); empty if unnamed
expected<std::string, error> generate_completion(shell which, std::string_view prog,
                                const cli_delimiter &delimiter = {},
                                const key_path &anchor = {},
                                std::string_view space_name = {}) const;
std::span<const schema_element> schema_elements() const;  // the declared schema, for emitters/derivation
config_space_builder expand() const;  // a NEW builder seeded with a deep copy of this space
```

One free function derives from a sealed space:

```cpp
key_recognizer recognizer_of(const config_space &space);
```

returns the schema-surface predicate an `argv_source` uses to reject undeclared
flags. The closure shares the space's immutable state and keeps it alive, so it
stays valid after the space is moved, reassigned or destroyed. It always answers
for the schema it was taken from; after reassigning the space, take a new
recognizer. It accepts an ordinal on the elements that have instances, plain or in brackets, see
[CLI Grammar](cli-grammar.md#ordinal-segment-rule--repeated-containers). See
[`examples/cli/argv_recognizer.cpp`](../examples/cli/argv_recognizer.cpp).

---

<a id="stack"></a>
## Composing sources: `source_stack`

`#include "nucleus/config_source/source_stack.h"`

The explicit, ordered set of sources handed to `load_config()`. **Order is
precedence**: a later-listed source overlays an earlier-listed one. Sources are
moved in and type-erased into `source_handle`s; the stack owns them.

```cpp
template <config_source... Ss> explicit source_stack(Ss... sources);
source_stack &push_back(source_handle h);
std::span<source_handle> layers();
std::size_t size() const;
bool empty() const;
```

A moved-from `source_handle` is empty (`valid()` is false). Calling it is a
contract violation that debug builds assert on. Release builds answer instead:
`pull()` returns `errc::unreadable_source` ("pull() on a moved-from
source_handle"), `capabilities()` returns an empty `capability_descriptor`,
`inheritance()` returns a default `inherit_declaration` (as a source that does
not inherit does) and `apply_projection()` does nothing.

```cpp
nucleus::runtime_source defaults;            // lowest precedence
defaults.set("server/host", "localhost").set("server/port", "8080");

nucleus::env_source env;                     // overrides defaults
env.set("server/host", "staging-host");

nucleus::argv_source argv(std::vector<std::string>{"--server-port=9090"});
argv.recognize_with(nucleus::recognizer_of(space));   // highest precedence

auto loaded = nucleus::load_config(space,
    nucleus::source_stack{std::move(defaults), std::move(env), std::move(argv)},
    {});
```

The shipped sources — `xml_source`, `env_source`, `argv_source`,
`runtime_source` — are documented in
[Shipped implementations](api-implementations.md); any plain struct satisfying
the [source concept](api-extending.md#source_concept) composes the same way.
See [`examples/composition/source_stack.cpp`](../examples/composition/source_stack.cpp).

---

<a id="load"></a>
## `load_config()` and `load_options`

`#include "nucleus/config_space.h"`

```cpp
load_result load_config(const config_space &space,
                        source_stack &stack,
                        const load_options &options = {});
load_result load_config(const config_space &space,
                        source_stack &&stack,         // inline composition: source_stack{...}
                        const load_options &options = {});
// load_result = expected<config, error>

struct load_options {
    std::optional<std::string>                        selection;   // strain to select
    strain_scope_policy                               scope = strain_scope_policy::space_open_container_closed;
    inherit_policy                                    inherit;     // chain admissibility + depth cap (default 16)
    std::vector<std::string>                          document_paths;
    std::function<source_handle(const std::string &)> make_document;
    std::size_t                                       expansion_budget = 0;  // max token substitutions in one load, spanning both passes; 0 = engine default (10000)
    std::size_t                                       expansion_byte_budget = 0;  // max bytes those substitutions produce, spanning both passes; 0 = engine default (67108864)
    log_sink*                                         log = nullptr;         // optional host sink for load-time warnings; nullptr = no logging
};
```

`load_config` is the one entry point. In order it:

1. expands `document_paths` through `make_document` (the host's "path → source"
   decision) and walks each document's inheritance chain (base documents first);
2. **auto-gates capabilities**: the schema's shape derives its requirements and
   the assembled stack is gated before any fold — a hard shortfall is a loud
   named error, a soft one degrades observably (no host call required);
3. folds all layers onto one keyspace, checking the path of every entry against
   the schema as it arrives and then expanding the `${...}` tokens in its value.
   The refused paths and primary-key values are collected and reported in one
   error, before anything is selected. They are also reported when a later source
   of the stack fails, whose own error then shows once they are corrected. Two
   faults are reported alone: the error of a document in `document_paths`, because
   every document and its chain is read before the first entry is checked, and the
   first bad primary key of a document, because the reader stops there. Any other
   fault of an entry ends the load at once, so what follows it is not checked.
   Examples are a path that does not parse, a path through a repeated container
   without an ordinal, a token that does not resolve, and an entry that does not
   fit a collection merged by key. Refused paths and key values collected before
   such a fault are reported in its place. Documents (and their inheritance
   chains) occupy the lowest ranks, then the stack's sources in stack order above
   them, so a stack source overrides document content, except a keyed value in the
   selected strain: that obeys the scope policy like a document's, in a collection
   merged by key as elsewhere, so under `file_level` and the default policy it does
   not replace content the policy keeps;
4. slices the selected strain, validates the values against the schema, converts
   typed paths, and freezes the result into an immutable `config`.

The stack is borrowed, not consumed: it stays valid afterward, so the same
stack can pre-flight via `check_capabilities()` and then load, or load more
than once. Any failure — a source pull error, a gate refusal, a token error, a
schema or conversion violation — returns an [`error`](#expected) whose `code`
names the failing pipeline stage and whose `message` carries the reason. A
value, a path or a text of the host that a message quotes cannot add a line to
it: control characters and line breaks in it are shown as escapes. A
[moved-from space](#config_space--the-sealed-space) is refused before any stage, with
`errc::sealed_builder`.

```cpp
const char *document = R"(<server host="127.0.0.1" mode="http"/>)";
auto make = [document](const std::string &) -> nucleus::source_handle {
    return nucleus::source_handle(
        nucleus::xml_source::from(
            nucleus::xml_source_options::of_string(document)));
};

auto loaded = nucleus::load_config(space,
    nucleus::source_stack{std::move(argv)},
    nucleus::load_options{.document_paths = {"config.xml"}, .make_document = make});
```

See [`examples/xml/xml.cpp`](../examples/xml/xml.cpp) (documents under argv),
[`examples/schema/strains.cpp`](../examples/schema/strains.cpp) (selection), and
[`examples/composition/layering.cpp`](../examples/composition/layering.cpp) (precedence and
provenance).

---

<a id="preflight"></a>
## Capability pre-flight: `check_capabilities`

`#include "nucleus/config_space.h"`

```cpp
gate_result check_capabilities(const config_space &space,
                               const source_stack &stack,
                               const load_options &options = {});
```

Runs the same capability gate `load_config()` runs, without pulling or folding, so a
host can validate fit ahead of a load; the pre-flight and the load never
disagree. The stack is borrowed const — it stays intact for the `load_config()` that
follows it. `gate_result` is `expected<gated_features, error>` — the honored
capabilities plus the observable degradations, or the hard-shortfall error
(`errc::unmet_capability`). A chain document that cannot be read and a moved-from
space are refused here too, each with its own code.

The derivation is shape-driven (`"nucleus/schema/capability_requirements.h"`,
`derive_capability_requirements(std::span<const schema_element>)`): any
non-root element requires `nesting` (hard), any repeated element requires
`duplicate_keys` (hard), any typed element requests `typed_scalars` (soft). A
hard capability is satisfied when ANY layer in the stack provides it. See
[`examples/sources/capability_gating.cpp`](../examples/sources/capability_gating.cpp).

---

<a id="configuration"></a>
## `config` — the resolved result

`#include "nucleus/config.h"`

The immutable, self-owning output of a load. Every value is copied out into an
owned string at the load boundary and the source buffers are dropped, so it
outlives every source and is freely thread-safe to read.

Normal resolved configurations come from `load_config()`. Low-level code that
already owns a raw path/value map can use the checked factory:

```cpp
static expected<config, error> config::from_values(
    std::map<std::string, std::string> values,
    provenance origins = {});
```

The factory returns `errc::malformed_source` for a malformed key path and
`errc::schema_violation` for a conflicting storage shape. It never returns an
invalid `config`; the unchecked map constructors are internal to resolution.

Repeated paths (both repeated containers and repeated leaves) are stored as
indexed scalars in the internal map: `"config/tags[0]"="a"`,
`"cluster/node[0]/port"="80"`, `"cluster/node[1]/port"="90"`.
The ordinals of a repeated leaf that `load_config()` resolved run from `0` without a gap,
whatever ordinals the layers wrote. Those of a repeated container may leave one, except
[where a selected instance writes into it](keyed-composition.md#primary-keyed-containers-without-a-merge-mode).
Every concrete instance of one canonical leaf agrees on which path segments
are indexed. A plain leaf and indexed instances of that same leaf cannot
coexist: `tags` conflicts with `tags[0]`, and a plain `route` leaf in one node
conflicts with an indexed `route[0]` leaf in another. `load_config()` and
`config::from_values()` reject that state before a `config` is constructed.

```cpp
std::optional<std::string> get(const std::string &key) const;
std::vector<std::string> get_all(const std::string &key) const;
bool contains(const std::string &key) const;
const origin *provenance_of(const std::string &key) const;   // "why is this value X?"
template<typename T> expected<T, error> get_as(const std::string &key) const;
template<typename T> expected<std::vector<T>, error> get_all_as(const std::string &key) const;
config_node root() const;            // entry point for the walk API
std::size_t size() const;
bool empty() const;
std::vector<std::string> keys() const;
```

- `get("cluster/node[0]/port")` — scalar at an exact indexed path.
- `get("cluster/node/port")` — returns `nullopt` when the path crosses a
  repeated container without an index.
- `get_all("cluster/node/port")` — gathers across all omitted ordinal
  dimensions in complete numeric tuple order; returns a one-element vector for
  non-repeated paths.
- `get_as<T>("cluster/node[0]/port")` — typed value at an exact indexed path.
- `get_as<T>("cluster/node/port")` — returns `errc::index_required` naming
  the container and instance count when the path crosses a repeated container.
- `get_all_as<T>("cluster/node/port")` — typed gather with the same segment
  matching and complete ordinal-tuple ordering as `get_all`.

Gather paths may qualify any subset of repeated dimensions. Every explicit
ordinal is an exact constraint; every omitted ordinal fans out across all
concrete instances. The raw and typed calls return the same sequence:

```cpp
// The fixture contains outer and inner ordinals 0, 1, 2, and 10. Each port is
// encoded as outer * 100 + inner.
cfg.get_all("cluster/node/route/port");
// {"0", "1", "2", "10", "100", "101", "102", "110",
//  "200", "201", "202", "210", "1000", "1001", "1002", "1010"}

cfg.get_all("cluster/node/route[10]/port");
// {"10", "110", "210", "1010"} -- inner ordinal fixed

cfg.get_all("cluster/node[2]/route/port");
// {"200", "201", "202", "210"} -- outer fixed; route[2] precedes route[10]

cfg.get_all("cluster/node[2]/route[10]/port");
// {"210"} -- fully qualified
```

`get_all_as<std::int32_t>` produces the corresponding integer vectors for
these paths. Numeric tuple comparison applies at every repeated segment; it
does not stop at the first repeated ancestor.

The typed reads return `expected<T, error>`; branch on the `code`, print the
whole `error` (or its `message`) for humans:

| Condition | `error.code` | `error.message` says |
|-----------|--------------|----------------------|
| path carries no value | `errc::absent_key` | the path is absent |
| path crosses a repeated container without an index | `errc::index_required` | names the container and instance count |
| path has a value but no converter | `errc::missing_converter` | the path declares no type converter |
| stored type does not equal requested type | `errc::mismatched_type` | type mismatch for the path |

Branching on the code is the supported host pattern:

```cpp
auto port = config.get_as<int32_t>("server/port");
int32_t resolved_port = 8080;                      // the fallback default
if(port)
    resolved_port = port.value();
else if(port.error().code != nucleus::errc::absent_key)
{
    std::cerr << port.error() << '\n';             // e.g. "mismatched_type: type mismatch for ..."
    return 1;
}
```

See [`examples/schema/typed.cpp`](../examples/schema/typed.cpp) and
[`examples/composition/reusable_space.cpp`](../examples/composition/reusable_space.cpp).

---

<a id="config_node"></a>
## `config_node` — the walk API

`#include "nucleus/config_node.h"` (included transitively by `"nucleus/config.h"`)

A value-semantic cursor into the resolved configuration tree. It holds a `const`
pointer to the immutable `config` and an owned path string. It is copyable and
never exposes internal storage. Its lifetime is tied to the `config` it was
derived from.

**Entry point:** `config::root()` returns a root-anchored cursor.

```cpp
const nucleus::config &cfg = loaded.value();
nucleus::config_node root = cfg.root();
```

**Navigation** — never fails loudly. A missing child or out-of-range index
yields a null-view that propagates through further navigation. Terminal
`as<T>()` returns `errc::absent_key` carrying the full attempted path.

```cpp
// Chained navigation: cluster -> node (repeated) -> [0] -> port.
auto port = cfg.root()["cluster"]["node"][0]["port"].as<std::string>();
// port is expected<std::string, error>; check before use.
if(port)
    std::cout << *port << '\n';
```

**Null-view chaining** — navigation through an absent key stays invalid:

```cpp
cfg.root()["nonexistent"]["child"].exists()  // false
cfg.root()["nonexistent"][0].exists()        // false
```

**Shape queries:**

```cpp
bool     exists() const;                   // true when the path exists in the config
node_kind kind() const;                    // scalar | container | repeated
std::size_t count() const;                 // instance count for repeated; 1 for scalar/container; 0 for absent
std::vector<config_node> children() const; // ordinal order for repeated; canonical order for container
std::string_view path() const;             // the key path that identifies this node
std::optional<std::string> value() const;  // raw string for scalars; nullopt for containers/absent
```

`node_kind` values: `node_kind::scalar`, `node_kind::container`,
`node_kind::repeated`.

**Typed read** — delegates to `config::get_as<T>()`:

```cpp
template<typename T>
expected<T, error> as() const;
```

`as<std::string>()` returns the raw scalar value directly without requiring a
registered converter.

**Example — iterate all ports across a repeated container:**

```cpp
auto nodes = cfg.root()["cluster"]["node"];
if(nodes.kind() == nucleus::node_kind::repeated)
{
    for(const nucleus::config_node &instance : nodes.children())
    {
        auto port = instance["port"].as<std::string>();
        if(port)
            std::cout << instance.path() << "/port = " << *port << '\n';
    }
}
```

**Pre-order visit** — `visit(fn)` calls `fn` at each node. Returning `false` at
any depth cancels the entire remaining visit from that anchor, including later
siblings. Repeated instances are visited in numeric ordinal order; distinct
sibling container fields in canonical order.

```cpp
cfg.root()["cluster"]["node"].visit([](const nucleus::config_node &n) {
    std::cout << n.path() << '\n';
    return true;   // continue
});
```

**Enter/leave walk** — `walk(walker)` has a deliberately different cancellation
contract. It provides nesting-aware callbacks through a `config_tree_walker`
subclass. `enter()` returning `false` prunes only that node's descendants;
later siblings are still visited, and `leave()` is still called for the pruned
node and on every later ascent.

```cpp
struct port_collector : nucleus::config_tree_walker
{
    std::vector<std::string> ports;

    bool enter(const nucleus::config_node &n) override
    {
        if(n.path().ends_with("/port"))
            if(auto v = n.value(); v)
                ports.push_back(*v);
        return true;
    }
    void leave(const nucleus::config_node &) override {}
};

port_collector collector;
cfg.root().walk(collector);
```

See [`examples/basics/quickstart.cpp`](../examples/basics/quickstart.cpp) (Part 2 repeated
container demo), [`tests/config_node/config_node_test.cpp`](../tests/config_node/config_node_test.cpp).

---

<a id="provenance"></a>
## Provenance: `origin`

`#include "nucleus/keyspace/provenance.h"`

`provenance_of(key)` returns the `origin` of the value that won, or `nullptr`.

```cpp
struct origin {
    std::size_t rank;        // precedence rank of the winning layer
    std::string layer;       // label: "stack[N]" for stack sources, "path:<path>" for documents
    owner_token owner;       // opaque token of the winning source
    std::optional<std::size_t> inheritance_layer;  // position within an inheritance chain, if any
};
```

See [`examples/composition/layering.cpp`](../examples/composition/layering.cpp).

---

<a id="key_path"></a>
## `key_path` — addressing the keyspace

`#include "nucleus/keyspace/key_path.h"`

A decomposed `/`-separated path. Construct from text via `parse` (fallible) or
from segments.

```cpp
static expected<key_path, std::string> key_path::parse(std::string_view text);
explicit key_path(std::vector<std::string> segments);

bool empty() const;
std::size_t size() const;
const std::vector<std::string> &segments() const;
const std::string &front() const;
const std::string &leaf() const;
key_path parent() const;                    // a/b/c -> a/b
std::string str() const;                    // canonical "/"-joined form

static bool is_indexed_segment(std::string_view seg);           // "node[0]" -> true
static std::string_view base_name(std::string_view seg);        // "node[0]" -> "node"
static std::uint64_t ordinal_of(std::string_view seg);           // "node[0]" -> 0
```

`parse` rejects leading/trailing separators and empty segments. A segment
containing `[` must be a valid indexed segment: non-empty base name, decimal
ordinal with no leading zeros (except a lone `0`), no greater than
`key_path::max_ordinal`, closing `]`. That bound is the largest value
`std::size_t` holds losslessly on every supported platform, so an ordinal beyond
it is reported as a malformed path rather than narrowed to fit.
Element names must not start with a digit — this keeps the CLI bijection
invertible (a digit-led segment after a repeated container is unambiguously an
ordinal). Most schema code can skip `key_path` entirely and pass a string to
`anchor::keyspace`.

---

<a id="emit"></a>
## Emitting: templates and documents

`#include "nucleus/config_emitter.h"` (the concept)

Output is the inverse of a source: a sealed space's declared schema projects
into a blank document template, and a resolved configuration renders back out.
The format-agnostic `config_emitter` concept is defined by owned results, and
rendering completes validation and serialization before any destination is
involved:

```cpp
template<typename Emitter>
concept config_emitter = requires(const Emitter e, const config_space &space,
                                  const config &config) {
    { e.render_template(space) }
        -> std::same_as<expected<std::string, error>>;
    { e.render_document(config, space) }
        -> std::same_as<expected<std::string, error>>;
};
```

Each shipped format exposes the pair as free functions in its own namespace,
plus a `struct emitter` modeling the concept:

| Format | Header | Owned free functions | CMake target |
|--------|--------|----------------------|--------------|
| XML  | `"nucleus/xml/xml_emitter.h"`   | `nucleus::xml::render_template` / `render_document`  | `nucleus::xml` |
| env  | `"nucleus/env/env_emitter.h"`   | `nucleus::env::render_template` / `render_document`  | `nucleus::env` |
| argv | `"nucleus/argv/argv_emitter.h"` | `nucleus::argv::render_template` / `render_document` | `nucleus::argv` |

```cpp
auto xml = nucleus::xml::render_document(config, space);
auto env = nucleus::env::render_document(config);
auto argv = nucleus::argv::render_document(config);

if(!xml)
    return 1;
std::cout << xml.value();
```

Ordinary XML document rendering is schema-aware: pass the same sealed space
used to load the configuration. It checks every concrete path and repeated role
before producing XML, for registered elements and for paths declared with
`register_schema` alike. It also refuses the text of a primary key that cannot
name an instance, such as one with a `/`, with the reason that a load gives. The
weaker `render_document_schema_blind(config)`
operation validates only what the configuration alone shows and is deliberately
explicit at the call site. It refuses a name or a character that XML does not
have, a value that holds the opening of a token, a value with fields beneath it,
an ordinal gap, one name with and without an ordinal, elements nested deeper than 64
levels, a key path longer than 4,096 characters, an instance of the container with
the primary key that is [named by ordinal](#ordinal-instances), a selected instance
whose name finds no value where its key field is required, and every ordinal, that of a list
element included, in a configuration loaded in a space that declares no path, since no
document gives an element an ordinal there. Only a load tells it which container holds the
key and whether the space declares a path, so for a configuration built with
`config::from_values` it checks none of the last three and leaves the text of the key out of
the path length. It cannot see that an element repeats, so a document with several siblings of
one name loads only under the schema that declares them repeated.

An XML document has one root element. A configuration with several top-level
keys, or with none, therefore needs a space name, which names the root:
`render_document(config, space, "site")` writes
`<site><alpha>…</alpha><beta>…</beta></site>`, and `with_space_name("site")`
reads it back. Without the name the render fails with `errc::malformed_source`.
`render_template` follows the same rule. It lists every declared element and
every path declared with `register_schema`; the env and argv templates list
elements only.

A configuration loaded from `<cluster/>` alone has no key, and it is written back without
a space name all the same, since that element names the root.

An XML document holds the empty container elements that the load saw in what it kept, such
as `<auth><tls/></auth>`, although the configuration has no key for them. A
[constraint group](constraint-groups.md#absent-containers) that only the element
satisfies therefore accepts the document too, and an instance that holds nothing else keeps
its place among its siblings. Where another source gives the element content, only the
content is written. A configuration built with `config::from_values` has no such element,
and the flat formats [cannot hold one](cli-grammar.md#flat-replay-and-repeated-anchors).

In XML a primary key is an attribute of its instance, unless its name is `inherit`
or `extend`. Those two attributes are [grammar to the reader](api-implementations.md#xml_source),
so such a key is written as a child element. A carriage return in a value is written as the
reference `&#13;`, since a parser reads a raw one as a line feed; the flat
formats, where it would end the line, refuse the value.

A stored string that holds the opening of a token, `${`, is refused in every format with
`errc::malformed_source`, because a load would read it as a token: it would expand it to
another string, or fail. This holds for a token that is not complete too, and no character
before the `${` escapes it. A dollar sign alone, two of them and one with a blank before the
brace, `$ {`, are data and are preserved. A template keeps an allowed value of that kind,
which is an annotation. To hand such a string to a load, write the entry yourself, with a
[quoted arm](#tree-references) behind a reference that finds no value, as in
`${rel:none ?? "${rel:host}"}`.

Checked delivery has the same distinction between the two operations:

```cpp
auto delivered = nucleus::xml::emit_document(config, space, std::cout);
auto weak = nucleus::xml::emit_document_schema_blind(config, std::cout);
```

The owned artifact preserves semantic state, not source formatting: reloading
with the same sealed schema and format settings preserves the exact concrete key
set and the stored strings of the artifact. Built-in deterministic converters
reproduce typed values; arbitrary host-converter determinism is not promised. Provenance and capability
degradations are recomputed by the new load rather than serialized. XML preserves
the complete validated subtree; flat argv and environment output preserve
concrete repeated paths as replayable overlays over the same structural base,
spelled and anchored only as
[CLI Grammar and Multi-Space Addressing](cli-grammar.md#ordinal-segment-rule--repeated-containers)
defines. An overlay cannot remove what the base holds, some artifacts are refused
over it, and the XML, environment and argv artifact of a selected instance adds the key
field where no source wrote it, and is refused where a load would refuse the name in that
field, be it for the field itself, a constraint group, an identity group or a keyref:
[Flat replay and repeated anchors](cli-grammar.md#flat-replay-and-repeated-anchors)
lists these cases, and where a replay differs from the emitted configuration.

The `emit_*` conveniences deliver the finished artifact to the destination's
stream buffer, and succeed only when that stream buffer accepted every byte of
it; a prefailed stream, a null or zero-accepting buffer, or a short write
returns `errc::unwritable_destination`. That code is a delivery failure; a
configuration the format cannot represent is rejected earlier by the renderer as
`errc::malformed_source`. An emitter never flushes: a later flush, close, or
persistence failure is the caller's and lies outside the emitter result, and the
prefix a short write already accepted is not rolled back. A repeated container
renders N sibling elements in XML or N indexed entries in env/argv, in numeric
ordinal order. See
[`examples/xml/round_trip.cpp`](../examples/xml/round_trip.cpp),
[`examples/xml/xml_persist.cpp`](../examples/xml/xml_persist.cpp), and
[`examples/xml/emit_template.cpp`](../examples/xml/emit_template.cpp).

---

<a id="expected"></a>
## `expected<T, E>` and `error` — fallible returns

`#include "nucleus/expected.h"` and `"nucleus/error.h"`

`expected<T, E>` is the fallible-return vocabulary used across the public API.
It mirrors `std::expected` (C++23). The aliases move to the standard type when
nucleus's language floor becomes C++23; that move changes the public type and
the exception a wrong-state accessor throws, so it is a breaking release. Until
then a wrong-state `value()` or `error()` throws `std::bad_variant_access`.
Truthy when it holds a value; construct the error alternative with
`nucleus::unexpected(e)`. Check every result — a load, a registration — rather
than discarding it.

Every public result channel carries `nucleus::error` as its `E`:

```cpp
enum class errc {
    unreadable_source, malformed_source, unwritable_destination,
    invalid_inheritance, unmet_capability, layering_violation, unresolved_token,
    invalid_selection, schema_violation, failed_conversion,
    rejected_registration, sealed_builder, absent_key, index_required,
    missing_converter, mismatched_type, ambiguous_result,
};
constexpr std::string_view to_string(errc code);

struct error {
    errc        code;       // machine-readable: branch on this
    std::string message;    // human-readable reason
};
std::string to_string(const error &e);                      // "code: message"
std::ostream &operator<<(std::ostream &os, const error &e); // same rendering
```

The codes follow the load pipeline (source → inheritance → gate → fold →
tokens → selection → schema → conversion), then registration, then typed
reads; `unwritable_destination` is the one output-side code, reported when a
destination will not accept a rendered artifact. A host branches on `code`; the human detail travels in `message`.
Host-supplied seams (converters, the registration policy verdict) still
traffic in plain reason strings — the engine attaches the code at the seam
where the failure class is known.

```cpp
auto loaded = nucleus::load_config(space, stack, {});
if(!loaded)
{
    std::cerr << loaded.error() << '\n';   // streams "code: message"
    if(loaded.error().code == nucleus::errc::invalid_selection)
        print_available_strains();
    return 1;
}
const nucleus::config &config = loaded.value();
```

---

<a id="owner_token"></a>
## `owner_token` — opaque identity

`#include "nucleus/identity.h"`

An opaque tag a host attaches to a registration. The core stores and surfaces it
(in conflict reports and provenance) but never interprets it. Default-constructed
tokens are anonymous and each is distinct; a token wrapping a value compares
equal to another wrapping the same type and value.

```cpp
owner_token();              // anonymous, distinct
explicit owner_token(T value);  // typed; equality by wrapped type + value
bool has_value() const;
```

---

<a id="diagnostics"></a>
## Diagnostics: `suggest_keys`, `conflict_report`

### `suggest_keys`

`#include "nucleus/diagnostics/key_suggester.h"` — "did you mean...?" over a set
of known keys. The load uses it automatically when rejecting an undeclared key.

```cpp
std::vector<std::string> suggest_keys(std::string_view unknown,
                                      std::span<const std::string> known,
                                      std::size_t limit = 3);
```

### `conflict_report`

`#include "nucleus/diagnostics/conflict_report.h"` — returned by
`config_space_builder::conflicts()` (and by the sealed space, which
carries the ledger forward). Two registrations claiming the same key path
produce one report that names every claimant and refuses to pick a winner;
adjudication is the host's.

```cpp
const std::string &key_path() const;
const std::vector<claimant> &claimants() const;
std::size_t size() const;
std::string describe() const;
```

`describe()` has one line for the key, one for each claimant and a closing one.
Control characters and line breaks in the key or in a location are shown as
escapes there; `key_path()` and `claimants()` return the texts as recorded.

See [`examples/basics/diagnostics.cpp`](../examples/basics/diagnostics.cpp).

---

<a id="completion"></a>
## Completion: `generate_completion`, `shell`

`#include "nucleus/completion/completion.h"` (for the `shell` enum)

Projects the registered schema into a static shell completion script through the
same flag mapping the CLI surface uses, so completion cannot drift from the CLI.

```cpp
enum class shell { bash, zsh };
expected<std::string, error> config_space::generate_completion(
                                                     shell which, std::string_view prog,
                                                     const cli_delimiter &delimiter = {},
                                                     const key_path &anchor = {},
                                                     std::string_view space_name = {}) const;
```

A host that re-delimits its CLI (`argv_source::delimit_with`) or anchors it
(`argv_source::anchor_at`) passes the same `cli_delimiter` and anchor here,
keeping the completed flags identical to the parsed ones. When `space_name` is
non-empty, every completion entry is prefixed with the space name, matching a
`multispace_argv_source` that routes tokens by their first segment. The name is
therefore a single segment, so `a/b` is refused, and so is a name that the delimiter
would split, such as `a-b` under `-`, whose flags would go to a space `a`. It is held to the same
bare-command-token grammar as `prog`, since the prefix reaches the generated
script's word list beside every flag it carries. Which anchors are refused, and
beneath which the script offers no flag, stands in
[CLI Grammar](cli-grammar.md#ordinal-segment-rule--repeated-containers).
An `enum_element`'s value set becomes that flag's completion candidates.
Registration refuses an allowed value carrying a control character, so every
candidate reaches the script as registered. A host that
builds a `completion_model` itself and renders it with an emitter skips that
rule and holds its values to it. Such a host also holds each flag to opening
with `-` or `+`, since zsh's `_arguments` refuses any other spec and the
program then completes nothing: in zsh 5.9 always, and before zsh 5.9 only when
the script offers that flag there, which it does unless the flag holds a byte
outside printable, non-syntax ASCII.

`generate_completion` is a pure read of the sealed schema. nucleus is a library,
not a CLI — it returns the script and the host decides how to surface it.

The bash script requires bash 5.0 or later. On older bash, including the bash 3.2
macOS ships as `/bin/bash` and the bash 4.4 of RHEL 8 and its rebuilds, the script
installs no completion.

In zsh, load the zsh script one of two ways. Either save it as a file named
`_nucleus_<ident>` in a directory on `$fpath` before `compinit` runs, where
`<ident>` is `prog` with every byte other than a letter, a digit or `_` replaced
by `_` &mdash; the name of the function the script defines, so `my-tool.v2`
installs as `_nucleus_my_tool_v2` &mdash; or source it after `compinit`, for
example from `.zshrc`. A file under any other name, such as `_my-tool.v2`, or
`_my_tool_v2` as releases before 0.4.2 documented it, completes nothing on the
first TAB, which only registers the function the script defines; completion
starts on the second. Remove a `_<ident>` file an earlier release installed:
`compinit` registers the first `#compdef` file it finds for a program, scanning
`$fpath` in order, so a leftover can be the one registered, and the program then
keeps the earlier release's completion, with no message. Then delete
`compinit`'s dump (`${ZDOTDIR:-$HOME}/.zcompdump`, or the file passed to
`compinit -d`) before starting a new shell: a dump written while the leftover
was installed still names it, and the program's completion then fails with
`function definition file not found`. The bash script loaded through
`bashcompinit` registers nothing, since zsh has no `BASH_VERSINFO`.

The zsh script supports zsh 5.0.8 and later, and its behavior is tested on zsh
5.0.8, 5.5.1, 5.8.1 and 5.9. An older zsh is not refused, but it is not supported.

zsh before 5.9 inserts the shell syntax in a flag unquoted, so a `*` in an
inserted flag is globbed and shell syntax in a delimiter runs when the command
line runs. Before zsh 5.9 the script therefore offers no flag holding any byte
outside printable, non-syntax ASCII, and it learns the version from zsh's
`is-at-least`. Printable, non-syntax ASCII means the letters, the digits and `%`,
`+`, `,`, `-`, `.`, `/`, `:`, `=`, `@` and `_`. So the space, the shell's syntax
characters, every control byte and DEL, and every byte of a non-ASCII character
each keep a flag out, and a flag holding a printable non-ASCII character, such as
`--größe`, is not offered before zsh 5.9. This includes the wildcard flags of a
repeated container, such as `--cluster-node-\*-port`, and every flag under a
delimiter holding such a byte. Before zsh 5.9, a repeated container's flag under
any other delimiter completes once every ordinal in it is typed, as
`--cluster-node-2-` completes to `--cluster-node-2-port`, and every other flag
completes as on zsh 5.9. zsh 5.9 offers every flag. It does not insert those
ASCII bytes as typed, and it inserts a non-ASCII character quoted or as typed,
depending on whether the platform's C library deems it printable, so one flag
can be inserted differently on Linux and on macOS.

Every function the script defines carries the `_nucleus_` prefix, which no
function of zsh's completion system uses. A program named after one of zsh's
completion functions, such as `tags`, `files` or `values`, therefore completes its
own flags, and on either install route the completion of other programs,
file-name completion and completions that call zsh's `_values` keep working. Two
programs whose names map to the same `<ident>`, such as `my-tool` and `my.tool`,
do share function names, in zsh as in bash, and do not complete correctly side
by side: a script sourced second replaces the first's functions, and on `$fpath`
the two files take one name. A
script for a program with a repeated container also defines
`_nucleus_<ident>-ordinal`, where `_nucleus_<ident>` names its completion
function; no program's completion function can take that name, since `<ident>`
holds no `-`.

`prog` reaches shell command position unquoted in the generated script, so it must
be a bare command token: it opens with a letter, a digit or `_`, and carries only
letters, digits, `.`, `_` and `-`. A name carrying a path separator, whitespace, a
newline or any shell metacharacter is refused with `errc::malformed_source` and no
script text is produced, as is a name opening with `-` (the shell would read it as
an option of the command the name was meant to occupy) or with `.` (a path
reference rather than a command). See
[`examples/cli/completion.cpp`](../examples/cli/completion.cpp) and
[`examples/cli/argv_delimiter.cpp`](../examples/cli/argv_delimiter.cpp).
