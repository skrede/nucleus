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
| `replace_by_ordinal` (default) | repeated container: kept unless the higher layer addresses its ordinal; repeated leaf: kept unless the higher layer gives the whole list | kept | repeated container: higher whole instance wins; repeated leaf: the higher element wins at its ordinal, and a whole list replaces the lower one |
| `unite` | kept | kept | **loud error** (duplicate across layers; strict-additive, no override) |
| `replace_by_key` | kept | kept | higher layer's **whole element** replaces the lower's |

- **`replace_by_ordinal`** is the default. A repeated container composes by ordinal position:
  each instance the higher layer supplies replaces, whole, the lower layer's instance at that
  ordinal, and an instance the higher layer does not address stays in place. A repeated leaf is a
  list of values under one enclosing instance, and a layer gives either the whole list or single
  elements of it. Entries without an ordinal, `cluster/tag=z`, are the whole list: they replace the
  lower one entirely, even with one value. A document always writes a list this way. Ordinals that
  run from `0` without a gap are the whole list too: over the tags `a`, `b` and `c`,
  `cluster/tag[0]=z` gives `z` alone, and `cluster/tag[0]=y` with `cluster/tag[1]=z` gives `y` and
  `z`. Any other set of ordinals addresses single elements: over the same tags,
  `cluster/tag[0]=x` with `cluster/tag[2]=z` gives `x`, `b` and `z`, and over the tag `a` alone
  `cluster/tag[2]=z` gives `a` and `z`. A layer is judged by all of its ordinals together, in
  whatever order it gives them, and never together with another layer. One layer uses one form for a
  list; a mix of entries with and without ordinals is refused with `errc::layering_violation`.
  After the last layer the list closes up, so its ordinals run from `0` without a gap, everywhere
  and under every mode. A repeated container keeps its gaps, except one
  that [a selected instance writes into](#primary-keyed-containers-without-a-merge-mode).
- **`unite`** unions the layers. It is strict-additive: re-introducing an existing identifier
  in a higher layer is a loud error (additions only, never an accidental override).
  So is an identifier that a named instance gives and also inherits, from content of the same
  document that names no instance.
- **`replace_by_key`** unions the layers, but a matching identifier replaces that whole
  element with the higher layer's version — never a per-field merge.

## Primary-keyed containers without a merge mode

A container with a primary key and no explicit keyed merge mode follows selected-strain
composition. The chosen strain's transient key segment is consumed while its entries are re-laid
onto the declared resolved paths. Within a repeated container, a higher-rank entry the scope policy
admits replaces, whole, the innermost instance it addresses; sibling instances stay in place. A
repeated leaf is replaced as a whole list or by its elements, as outside a selected instance.

After the selected entries are re-laid, the instances of a repeated container are re-indexed to
contiguous ordinals in their existing relative order, but only a container that the selected instance
writes into closes up. With `cluster/server/a/node[5]/port=1`, an inherited
`cluster/server/node[3]/label=L` moves to `node[0]` and the instance's own node to `node[1]`; where
`a` gives no node, the inherited one stays at `node[3]`. An instance that a
[command-line override](cli-grammar.md#ordinal-segment-rule--repeated-containers) adds closes up with
the others there, but an override alone makes no container close up. Layering does not reorder
surviving instances, and an instance whose values the scope policy all keeps out leaves no gap in a
container that closes up. One that a document gives with an empty container alone is an instance
like any other and keeps its ordinal: a selected strain holding
`<route><tls/></route><route><port>1</port></route>` resolves the second element's content at
`route[1]`, as a repeated container outside a selected strain does. A document with an empty
repeated element, such as `<route/>`, is refused. Every moved value retains its recorded provenance
at the new ordinal. See the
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
(defining-layer rank, then original ordinal), and provenance travels with every instance. An
instance that an argv flag [adds](cli-grammar.md#ordinal-segment-rule--repeated-containers) after
the merge follows by its own ordinal, and the ordinals close up again.
Within an instance the shape is the one stored without a merge mode: a repeated leaf keeps
every value, at `endpoints/output[0]/tag[0]` and `endpoints/output[0]/tag[1]`. Its ordinals close
up, so `endpoints/output[0]/tag[2]` alone loads as `tag[0]`, and a nested repeated container keeps
its gaps, in a selected instance too.
A path must give the ordinal of each repeated element nested in the instance or enclosing the
collection (`endpoints/output[0]/hop[0]/host`), or the load fails with `errc::malformed_source`.
The merge runs after all layers are folded. In a load with a named instance it runs for the
selected one and compares only the elements that this instance would load: those that the scope
policy admits and that did not go with a replaced enclosing instance. What a document supplies
without naming an instance ranks below what the named instance gives itself. The collections of
an instance that is not selected are not merged, but a duplicate or missing identifier in them
still fails the load.

## Flat sources

A runtime, environment or argv layer can give a keyed collection plain entries, with no
ordinal: `endpoints/output/name=a`, `endpoints/output/addr=1`, `endpoints/output/name=b`.
The identifier opens each instance, and the fields after it belong to that instance until the
next identifier, so an instance may leave an optional field out. Within one layer:

- A field before the first identifier belongs to the instance only when the layer gives one
  identifier for the collection; with more, the load fails with `errc::layering_violation`.
- A field given twice within one instance is refused with `errc::layering_violation`, which
  catches a source that lists every name first and every address after.
- One layer uses one form for a collection, explicit ordinals or plain entries; a mix is refused.
  The same holds for each list of repeated leaves inside an instance. Different layers may use
  different forms, and an argv ordinal override (`--endpoints-output-0-addr`) patches the merged
  instance.
- An empty container element (`endpoints/output/tls` written empty) is a field like any other.
- A collection under two instances of a repeated parent is grouped per parent.
- The same identifier twice opens two instances, refused as a duplicate within the layer.

A flat layer may address the instance selected by its key with and without its name. The entries of both
forms at one ordinal make one element: `cluster/server/a/route[0]/id=x` with
`cluster/server/route[0]/method=get` is the route `x` with that method. A leaf, or a list of
repeated leaves, that the layer gives in both forms is refused with `errc::layering_violation`,
the identifier included, where the selected instance would load both. One layer may therefore pass
with one selection and fail with another: `cluster/server/b/route[0]/id=x` with
`cluster/server/route[0]/id=x` is refused when `b` is selected and loads when `a` is. The refusal
falls away when a higher layer replaces the element whole, which only `replace_by_key` does. Two
different identifiers in the two forms stay refused, since they leave open which element the
layer means. A list also loads when a higher layer gives it whole, as
`--cluster-server-route-0-tag[0]=z` does; a flag that sets one field excuses none. Plain
entries are numbered from `0` in each form, so
`cluster/server/a/route/id=x` with `cluster/server/route/id=y` gives the identifier of one
element twice; an explicit ordinal keeps the two apart. In a document the content that names no
instance is inherited instead, and its elements stay apart from those of the instance.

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

- No shipped mode field-merges, so a resolved element is wholly from one layer. That includes what
  an instance without a primary key supplies to a named one:
  `<server><route id="x" port="80"/></server>` beside
  `<server name="a"><route id="y"/></server>` gives `a` two routes, `x` with port `80` and `y`
  without a port. With one identifier on both sides, `replace_by_key` keeps the element of the
  named instance, and `unite` refuses the load. An instance
  [named by ordinal](api-using.md#ordinal-instances) inherits in the same way, from any source.
- Identity-group uniqueness is enforced on the **merged** tree.
- A layer that writes a plain field of the instance enclosing a keyed collection replaces that
  instance whole, so only the elements that layer supplies remain; a layer that writes only into
  the collection merges it by its mode (see the docs/api-using.md section "Repeated elements").
- A flat layer's instances are grouped by their identifier before the merge (see
  [Flat sources](#flat-sources)), so the merge sees the same instances whichever form a layer used.
