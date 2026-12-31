# Constraint Groups & Identity Groups

nucleus models a *relationship between sibling fields* as a **container-scoped
constraint group** — distinct from the per-element axes (`required`, `unique`,
`identity`). A group is declared against a container anchor and enforced on the
resolved, sliced tree; a resolved-tree violation is a loud diagnostic naming the
parties, surfaced through the `load_config` result as `errc::schema_violation`.

## Error channels

Duplicate-identifier and uniqueness failures use the vocabulary of the stage that detects them:

| Detection stage | Error code | When it fires |
|-----------------|------------|---------------|
| Source parsing | `errc::malformed_source` | One document is malformed in itself, such as two primary-keyed instances carrying the same key. |
| Layer composition | `errc::layering_violation` | Combining layers finds an identity collision before instances have final ordinals, so the diagnostic names layers rather than positions. Also when primary-keyed instances share a `unique` value, even within one layer: they are compared before one is selected, and the diagnostic names the instances. |
| Resolved-tree validation | `errc::schema_violation` | Validation finds an identity or uniqueness collision after concrete paths exist, so the diagnostic names those paths. |

The error code alone is the discriminator a host branches on; the message supplies human detail in
the vocabulary available at that stage. When one validation run finds several violations, they
arrive as one `error` whose message begins with `schema validation failed:` and appends every reason
as `\n  - <reason>`. Reasons are therefore separated by exactly one newline. A host reads that
message rather than iterating a public violation structure.

A quoted value, path or name cannot add a line to that message. A control character or a
bidirectional control in it is shown as an escape such as `\n` or `\x1b`; everything else, UTF-8
letters and backslashes included, is shown as it is. The verdict that a `validate_group` validator
returns is shown the same way, so a verdict of several lines reads as one line with `\n` in it.

There are two families over one substrate (a container-anchored member set + a clause +
a named diagnostic):

1. **Exclusion / choice** — cardinality over the active members of one container instance.
2. **Identity / key** — uniqueness of one identifier field across a set of element-types.

Runnable example: [`examples/schema/constraint_groups.cpp`](../examples/schema/constraint_groups.cpp).

## Exclusion groups

```cpp
#include "nucleus/schema/constraint_group.h"

builder.register_constraint_group(
    exclusion_group("cache_policy", anchor::keyspace("server/cache"))
        .members({"eager", "lru", "ttl"})
        .at_most(1));
```

The cardinality verb is the terminal — `at_most(n)`, `exactly(n)`, or `at_least(n)` —
counted over the **active** members of *each* instance of the anchor container (a
repeated container is checked per instance).

A bound that no configuration can meet is refused at registration: `exactly(n)` or
`at_least(n)` with `n` larger than the number of members returns
`errc::rejected_registration`. In a `choice` each option counts as one member.

### Absent containers

Leaving the anchor container out does not evade a minimum. Which instances `exactly(n)` and
`at_least(n)` are checked on depends on the innermost container, at or above the anchor, that
is repeated or holds the primary key:

| That container | Checked on |
|----------------|------------|
| none | The anchor, exactly once. An absent anchor has no active member. |
| above the anchor | Every existing instance of that container, whether or not it holds the anchor. |
| the anchor itself | Every existing instance. A missing instance is not checked. |

With the group on `server/auth` and a keyed `server`, a configuration without any server
loads, and a selected server without `auth` is refused. A repeated `server` behaves the same
for each of its instances, and so do servers
[named by ordinal](api-using.md#ordinal-instances). Each instance is judged with what it
inherits: with `exactly(1)` of `token` and `cert`, `server/auth/token=t` beside
`server[0]/host=h` loads, and beside `server[0]/auth/cert=c` it is refused, since `server[0]`
holds both.

`at_most(n)` and a host validator (`validate_group`) run only on a container that is present.

A container is present when the configuration holds a value in it, or when a document holds it
as an empty element, such as `<tls/>`. Such an element stores nothing, yet a validator on it
runs, as a member of a group it is active, and a minimum counts it. A validator sees it as a
node that holds the empty string. Apart from constraint groups only the check for required
fields sees it, since it makes the repeated instance that holds it known: with `h` required in
`node`, `<node><tls/></node>` is refused. An XML document emitted from the result holds it
again; an environment or argv artifact
[cannot](cli-grammar.md#flat-replay-and-repeated-anchors). On a repeated instance of a later
source that holds nothing else, it replaces no earlier instance and joins the one at that
ordinal: `<node><plain/></node>` above `<node><tls><ca>c</ca></tls></node>` makes both members
active in `node[0]`. On the container that holds the primary key an empty element adds nothing.
On a repeated container a document with one is refused with `errc::malformed_source`, and one
that a source of your own reports adds nothing.

### Member activation — `when_value`

A bare member is active iff [present](#absent-containers). A `when_value` member is active iff its resolved
value equals the given value — the natural shape for a boolean/enum toggle. Mixed sets
are the norm:

```cpp
exclusion_group("cache_policy", anchor::keyspace("server/cache"))
    .member("eager", when_value("true"))   // active only when eager == "true"
    .member("lru")                          // active iff present
    .member("ttl")
    .at_most(1);
```

`when_value` matching is an **exact-string** compare &mdash; the resolved value must
equal the given string byte-for-byte. This is deliberately distinct from the
case-insensitive bool converter: `when_value("true")` activates on `true` but not on
`True` or `TRUE`. A member that resolves to an indexed instance path (a repeated
element, whose value lives at `member[0]` rather than the plain path) is matched at its
concrete instance.

`mutually_exclusive("name", anchor, {"a", "b"})` is sugar for a two-member `at_most(1)`.

### Choice over `all_of` bundles

A member may be an `all_of({...})` co-required bundle (all-or-none — a partially-present
bundle is its own violation). `choice(...)` selects exactly N bundles, for mode selection:

```cpp
builder.register_constraint_group(
    choice("auth_mode", anchor::keyspace("server/auth"))
        .option(all_of({"cert", "key"}))    // TLS bundle
        .option(all_of({"token"}))          // token bundle
        .exactly(1));
```

### Host-validator valve — `validate_group`

For the rare rule cardinality cannot express, a host validator runs over each resolved
container instance. There is deliberately **no** predicate/boolean-constraint grammar —
the valve is the escape hatch:

```cpp
builder.register_constraint_group(validate_group(
    "ttl_positive", anchor::keyspace("server/cache"),
    [](const config_node &cache) -> expected<void, std::string> {
        auto ttl = cache["ttl"].value();
        if(ttl.has_value() && *ttl == "0")
            return unexpected(std::string("ttl must be greater than zero"));
        return {};
    }));
```

A validator reports through its result alone. It must not count its calls or change
anything, since one load can call it more than once for the same instance.

### Keys that no source wrote

A group sees the primary key of a selected instance as a member only where a source wrote the
key field. `cluster/server/a/alias=x` with `a` selected has no `cluster/server/name`, so it
loads under `at_most(1)` of `name` and `alias`. Every
[artifact](cli-grammar.md#flat-replay-and-repeated-anchors) of that configuration would hold
the name, so the load judges its content a second time with the key in it, by all groups and
keyrefs. A refusal of this second pass does not fail the load. The renderers report it when
they refuse the artifact.

A `validate_group` validator therefore runs twice, for each instance of its container, in a
load that succeeds and selects an instance whose key no source wrote. In every other load it
runs at most once. In the second pass the key field holds the name, and nothing tells
the validator that no source wrote it. An exception that it throws leaves `load_config` in the
first pass. In the second pass it counts as a refusal of the key, and the message of the
renderers holds the text of a `std::exception`. There is no second pass for a name that finds
no value or cannot name an instance, such as the text `x/y` of a reference.

## Identity groups

An identity group declares a **namespace** that pools one identifier `field` across the
instances of several repeated member element-types under one parent container. The
identifier must be **present and unique within a slice** (`xs:key` semantics):

```cpp
#include "nucleus/schema/identity_group.h"

builder.register_identity_group(
    identity_group("component_names", anchor::keyspace("server/pool"))
        .members({"worker", "gateway"})
        .field("name"));
```

- The group may be anchored at the root, `anchor::root()`, when its member element-types
  are top-level elements.
- The collision key is the **identifier value alone** — the same value under two
  different element-types is also an error (a reference by name would be ambiguous).
  The diagnostic names both colliders and their element-types.
- Uniqueness scope is the resolved slice: with a primary key, each selected strain owns
  an independent namespace, so a name may recur across strains. Each instance
  [named by ordinal](api-using.md#ordinal-instances) and each instance of a repeated
  container owns a namespace too, in which an identifier that the instance inherits counts
  like its own.
- The identifier is a **handle**, not a second primary key: it does not slice and is
  never consumed. It survives as readable data — the merge key for keyed composition and
  the target of a keyref.
- Namespace names are validated against a reserved-prefix carve-out so a host identifier
  can never shadow a builtin.

### Keyrefs beneath repetition

A keyref inside an instance finds its target in the namespace of that instance, in validation
and in `follow_keyref()`; one outside searches every instance. See
[Repeated-scope candidate derivation](keyref.md#repeated-scope-candidate-derivation).

## What is out of scope

- A predicate / boolean-constraint grammar (the Helm/Terraform conditional-soup
  anti-feature). The host-validator valve covers the rare case.
- Per-member `field` override on an identity group (the field name is uniform across the
  member set; per-member override is a later extension).
