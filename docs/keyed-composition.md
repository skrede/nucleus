# Keyed Composition (cross-layer merge modes)

When a configuration is assembled from layered sources (a base document, an override, the
command line), a **repeated/identified collection** needs a rule for how a higher layer
combines with a lower one. nucleus declares that rule schema-side as a `merge_mode` on the
collection element. The mode changes only the *combine operation* within the existing
source-stack precedence order — it never changes layer ordering.

Runnable example: [`examples/schema/keyed_composition.cpp`](../examples/schema/keyed_composition.cpp).

## The three modes

```cpp
#include "nucleus/schema/schema.h"

// Default — replace_by_ordinal — needs no annotation:
builder.register_element(repeated_element("output", anchor::keyspace("endpoints")));

// unite / replace_by_key are set with merging(...):
builder.register_element(
    merging(repeated_element("output", anchor::keyspace("endpoints")), merge_mode::unite));
```

| Mode | Identifier only in lower | only in higher | same identifier in both layers |
|------|--------------------------|----------------|--------------------------------|
| `replace_by_ordinal` (default) | repeated container: kept unless the higher layer addresses its ordinal; repeated leaf: kept only when the higher layer omits the leaf | repeated container: kept; repeated leaf: the higher layer's whole list | repeated container: higher whole instance wins; repeated leaf: higher whole list wins |
| `unite` | kept | kept | **loud error** (duplicate across layers; strict-additive, no override) |
| `replace_by_key` | kept | kept | higher layer's **whole element** replaces the lower's |

- **`replace_by_ordinal`** is the default. A repeated container composes by ordinal position:
  each instance the higher layer supplies replaces, whole, the lower layer's instance at that
  ordinal, and an instance the higher layer does not address stays in place. For a repeated leaf,
  the unit is the whole value list under one enclosing instance: a higher layer that supplies the
  leaf replaces the lower list entirely, even when the higher list contains one value.
- **`unite`** unions the layers. It is strict-additive: re-introducing an existing identifier
  in a higher layer is a loud error (additions only, never an accidental override).
- **`replace_by_key`** unions the layers, but a matching identifier replaces that whole
  element with the higher layer's version — never a per-field merge.

## Primary-keyed containers without a merge mode

A container with a primary key and no explicit keyed merge mode follows selected-strain
composition. The chosen strain's transient key segment is consumed while its entries are re-laid
onto the declared resolved paths. Within a repeated container, a higher-rank entry the scope policy
admits replaces, whole, the innermost instance it addresses; sibling instances stay in place. A
repeated leaf remains a whole-list unit under one enclosing instance.

After the selected entries are re-laid, surviving instances are re-indexed to contiguous ordinals in
their existing relative order. Layering does not reorder surviving instances, and an instance that
resolves no value leaves no gap: a selected strain holding `<route/><route>…</route>` resolves the
second element's content at `route[0]`. A repeated container outside any selected strain keeps the
gap: `<node/><node>…</node>` resolves the second element's content at `node[1]`. Every moved value
retains its recorded provenance at the new ordinal. See the
[constraint-group error channels](constraint-groups.md#error-channels) for the public codes used by
duplicate-identifier and uniqueness failures.

## The merge key

`unite` and `replace_by_key` merge **by the identity-group field value**, never by ordinal
(the .NET `IConfiguration` array-merge-by-index bug is the canonical anti-pattern). They
therefore **require an `identity_group`** (see [constraint-groups.md](constraint-groups.md))
whose `field` is the merge key. A keyed mode with no covering identity group refuses to build:
`config_space_builder::build()` returns `errc::rejected_registration`, and so does a keyed mode on
an element that is not a `repeated_element`, since only a repeated element has instances to merge.
So does a keyed mode on an element inside a collection merged by key: the merge of the enclosing
collection already decides the inner one. Leave the inner element on `replace_by_ordinal`; an
identity group on it still refuses a duplicate key within an instance.
An instance missing its key, or giving it an empty value, fails the load with
`errc::schema_violation`:

```cpp
builder.register_element(
    merging(repeated_element("output", anchor::keyspace("endpoints")), merge_mode::unite));
builder.register_identity_group(
    identity_group("output_names", anchor::keyspace("endpoints"))
        .members({"output"}).field("name"));   // "name" is the merge key
```

The namespace may sit at `anchor::root()` when the repeated element is a top-level one.

Surviving instances are re-indexed to contiguous ordinals in a stable order
(defining-layer rank, then original ordinal), and provenance travels with every instance.
Within an instance the shape is the one stored without a merge mode: a repeated leaf keeps
every value, at `endpoints/output[0]/tag[0]` and `endpoints/output[0]/tag[1]`.
A path must give the ordinal of each repeated element nested in the instance or enclosing the
collection (`endpoints/output[0]/hop[0]/host`), or the load fails with `errc::malformed_source`.
The merge runs after all layers are folded and before strain slicing, so it sees every layer
and the key is still present; it composes with primary-key strain selection (a keyed
collection nested inside a selected strain merges within that strain), apart from the known
limitation under [Interactions](#interactions).

## Flat sources

A runtime, environment or argv layer can give a keyed collection plain entries, with no
ordinal: `endpoints/output/name=a`, `endpoints/output/addr=1`, `endpoints/output/name=b`.
The identifier opens each instance, and the fields after it belong to that instance until the
next identifier, so an instance may leave an optional field out. Within one layer:

- A field before the first identifier belongs to the instance only when the layer gives one
  identifier for the collection; with more, the load fails with `errc::layering_violation`.
- A field given twice within one instance is refused with `errc::layering_violation`, which
  catches a source that lists every name first and every address after.
- One layer uses one form for a collection, explicit ordinals or plain entries; a mix is
  refused. Different layers may use different forms, and an argv ordinal override
  (`--endpoints-output-0-addr`) patches the merged instance.
- An empty container element (`endpoints/output/tls` written empty) is a field like any other.
- A collection under two instances of a repeated parent is grouped per parent.
- The same identifier twice opens two instances, refused as a duplicate within the layer.

## `modify_by_key` is deferred — and why

A deep field-patch-by-key mode (`modify_by_key`) is **not** shipped. Every mature
layered-config system that added deep keyed-list merge regrets it: it needs authoritative
per-field schema metadata (which Kubernetes encodes in struct tags and Kustomize still
mis-merges without), it has ambiguous element ordering, it produces silent wrong-merge
surprises, and it needs a null/delete sentinel that then can't *set* null (RFC 7396).

The supported idiom for altering an inherited element is to **redeclare the whole element**
under `replace_by_key` and share values via references and tokenizers
(`${rel:}` / `${abs:}` — see [tree references](query-selector-api.md)), which is
deterministic, schema-free, and lossless.

## Interactions

- No shipped mode field-merges, so a resolved element is wholly from one layer, with one
  exception. What an instance without a primary key supplies to a collection is combined with
  the elements of the named instance by position and field by field, whatever their keys, and
  the named instance wins where both set a field:
  `<server><route id="x" port="80"/></server>` beside
  `<server name="a"><route id="y"/></server>` gives one route with `id` `y` and `port` `80`,
  and no error says so. A constraint group (exclusion/choice) then sees an element made of
  two, and can refuse a route that is valid on its own. State every field of such an element
  in the named instance.
- Identity-group uniqueness is enforced on the **merged** tree.
- A layer that writes a plain field of the instance enclosing a keyed collection replaces that
  instance whole, so only the elements that layer supplies remain; a layer that writes only into
  the collection merges it by its mode (see the docs/api-using.md section "Repeated elements").
  Two cases are a known limitation, to be fixed. Under `strain_scope_policy::file_level`, when the
  space declares a primary key and the load holds no named instance, a layer of an inheritance chain
  still merges the collection by its mode, so lower elements can stay beside the replacement. And
  within a named instance `unite` still refuses an identifier that the replaced instance held.
- A flat layer's instances are grouped by their identifier before the merge (see
  [Flat sources](#flat-sources)), so the merge sees the same instances whichever form a layer used.
