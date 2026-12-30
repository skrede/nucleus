# CLI Grammar and Multi-Space Addressing

## Single-space CLI

`argv_source` maps `--a-b-c=v` flags onto the same keyspace every other source
feeds. The default delimiter is `-`; any other choice passes through
`cli_delimiter::parse` before `argv_source::delimit_with()` can hold it. With
delimiter `_`:

```
--server_host=127.0.0.1  →  server/host = "127.0.0.1"
```

### Delimiter grammar

`cli_delimiter::parse` accepts a delimiter only when all of the following hold.
A rejected delimiter comes back as a reason string; it is never silently
repaired.

- It is nonempty.
- It does not contain `=` — the flag's key/value split would move.
- It contains neither a carriage return (CR) nor a line feed (LF) — a rendered
  record would end early. The flat renderers reject those same two bytes, and
  `=`, anywhere in a rendered key, and `config::from_values` rejects them in a
  submitted key.
- It carries no other control character either: no C0 byte, DEL, C1 control or
  Unicode Bidi_Control code point. The delimiter is drawn into every flag the
  completion menus and the help text show.
- It does not contain `[` or `]`, which spell the ordinal index.
- It is neither all ASCII digits nor opening with one — either would be
  indistinguishable from an ordinal segment while the flag is being typed.
- A multi-character delimiter must not contain `/`. The single-character `/`
  form is accepted, and is the one delimiter that is itself the keyspace
  separator: the flag body and the key path are then the same string.

For reading, invertibility remains the host's contract: no schema segment may
contain the chosen delimiter as a substring, exactly as no segment may contain `-`
under the default. A flag splits at the first delimiter from the left, so under
`--` the flag `--a---b` reads as `a/-b` and never as `a-/b`.

The argv renderer does not rely on that contract. It refuses a key that has no flag
of its own with `errc::malformed_source`, whatever other keys there are:

- a key with a segment of digits only, such as `server/2/port`. Its flag
  `--server-2-port` is that of `server[2]/port`. Rename the element, or use the
  environment artifact, which holds the key path itself;
- a key whose flag does not split back into its segments under the delimiter and the
  space name, such as `a-b/c` under `-`, `a-/b` under `--`, or any key with the space name
  `x.` under `.` or with one that is not a single segment. Choose another delimiter or space
  name.

Over everything that the renderer writes, the mapping is a bijection: each flag names one
key and reads back as it. `emit_template` / `emit_document` / `generate_completion` and
`argv_source` all share one grammar when given the same delimiter, anchor and space name:
the *trio invariant*. Completion refuses the space names that the renderer refuses, so `a-b`
is no space name under `-` for either.

## Ordinal segment rule — repeated containers

A repeated container's instances are addressed via a plain decimal ordinal
segment in the flag. The ordinal takes the place of the `[N]` bracket in the
FQN keyspace path:

```
--cluster-node-0-port=v  ⇄  cluster/node[0]/port
--cluster-node-1-port=v  ⇄  cluster/node[1]/port
```

**Which elements take which spelling.** A flag can also write the bracket out, on every
element that has instances. The two spellings may stand in one flag, as in
`--cluster-node-0-tag[0]=v`:

| Element | Plain ordinal | Bracket |
|---------|---------------|---------|
| repeated container | `--cluster-node-0-port=v` | `--cluster-node[0]-port=v` |
| repeated leaf | none | `--cluster-tag[0]=v` |
| container with a primary key, its instances [named by ordinal](api-using.md#ordinal-instances) | none: `--cluster-server-0-port=v` reads `0` as a key | `--cluster-server[0]-port=v` |

An ordinal on any other element is refused, such as the bracket in `--cluster[0]-mode=v`,
and so is a second one for the same container, as in `--cluster-node-0-0-port=v`.

**Accepted ordinal domain.** An instance ordinal is 1 to 10 decimal digits
without a leading zero, whose value is no greater than `key_path::max_ordinal`,
which is 4294967295. So `0` names the first instance, `00` and `01` name none, and
each instance has one plain spelling. A source with the recognizer of the space
refuses a leading zero as an unknown flag. From every other source it is a
malformed key path, `cluster/node/00/port` from a runtime source included. A
longer digit run, or a larger value, is rejected as a malformed key path: it is
never truncated and never wrapped, in either direction of the bijection. The
bound is not arbitrary. It is the largest ordinal every supported platform
represents losslessly in the type the read API hands back, so a key path that
parses on one target parses to the same number on all of them. The header
carries this bound as that named constant, and this document and the constant
state one figure.

**Disambiguation rule.** Schema element names must not start with a digit
(enforced at schema registration; XML element names already forbid this). A
digit-led segment that immediately follows a repeated container is therefore
unambiguously an ordinal index, making the bijection invertible.

**A plain ordinal in argv is override-only.** It can set or replace a field at
an in-range index; it cannot create new instances or extend a collection.
Supplying an out-of-range index is a loud error that names the actual
instance count. To add an instance, write the bracket or use another source.

A flag that overrides a field gives every repeated container that it crosses an ordinal, one
[merged by key](keyed-composition.md#the-merge-key) included. `--cluster-node-0-way-via=x` leaves
out that of `way` and is refused with `errc::malformed_source`, whether the node holds a `way` or
not, and so is `--way-via=x` beneath the anchor `cluster/node[0]`. Write
`--cluster-node-0-way-0-via=x`, or `way[0]` to add the first one.

An entry that such a flag adds to a collection merged by key takes the next place in it, whatever
the ordinal in the bracket: over a node without a route, `--cluster-node-0-route[7]-id=r1` loads
`route[0]`. A plain ordinal beside it counts the entry at that place.

Only `argv_source` and the views of `multispace_argv_source` override by a plain
ordinal, and a source of your own that wraps one of them and
[hands on its `anchor_depth()`](api-extending.md#affordances). From any other source, one that
wraps `argv_source` without that function included, with an anchor or without,
`cluster/node/0/port` names the instance as `cluster/node[0]/port` does: it replaces `node[0]`
whole, or adds it when no lower layer holds it.

**An ordinal in the anchor of an argv source counts as a plain one.** Beneath the anchor
`cluster/node[0]`, `--port=9` is `--cluster-node-0-port=9`: it changes the port of the instance
that exists and keeps everything else of it. Beneath `cluster/node[5]` it is refused as out of
range where no instance has that ordinal. What the flag spells behind the anchor keeps its
meaning: `--tag[0]=y` gives the whole list of that instance.

The container with the primary key has no plain ordinal, so its bracket stays one in an anchor.
Beneath `cluster/server[0]`, `--port=9` keeps the other fields of that server. The instance has to
exist here as well, in a layer below the flags: beneath `cluster/server[7]` the flag is refused as
out of range where none of these holds that server, even if a layer above the flags adds it.

An anchor that names the server by its key takes no ordinal behind the key, since a plain ordinal
counts the instances as the selected server loads them. With `a` selected, anchor at
`cluster/server/node[0]`; beneath `cluster/server/a/node[0]` every flag is refused.

An ordinal in an anchor therefore never adds an instance. To add one, or to replace an instance of
a repeated container whole, spell the bracket in the flag: `--cluster-server[7]-port=9`,
`--cluster-node[0]-port=9`.

Give an anchor its ordinal in brackets. The source reads `cluster/node/0` as well, and `--port=9`
beneath it changes the first node. The argv renderer and completion take that `0` for the name of an
element: beneath such an anchor they write and offer nothing, without an error.

A flag that spells every ordinal in brackets is an entry like that of any other source, with
`recognize_with(nucleus::recognizer_of(space))` or without. `--cluster-node[5]-port=1` adds
`node[5]` when no lower layer holds it, and `--cluster-node[0]-port=1` replaces the first instance
whole: over `node[0]/{label=L, port=8}` it leaves the port alone and no label. To change one field
and keep the others, use the plain ordinal. A flag for a list of the instance,
`--cluster-node[0]-tag[0]=z`, keeps the other fields, and so does one for a field of a keyed
instance, `--cluster-server[0]-port=v`.

zsh reads an unquoted `[0]` as a pattern, so quote a bracketed flag that you type there:
`'--cluster-node[0]-port=1'`.

List ordinals from `0` without a gap give a [whole list](keyed-composition.md#the-three-modes),
however a flag spells the instance around it. Over the tags `a` and `b`, both
`--cluster-node-0-tag[0]=z` and `--cluster-node[0]-tag[0]=z` leave `z` alone, and `tag[1]=z` in
either gives `a` and `z`. The flags of one layer are judged together, for each list of one
instance by itself: over the tags `a`, `b` and `c`, `--cluster-node-0-tag[0]=y` with
`--cluster-node[0]-tag[1]=z` gives `y` and `z`, whatever other flags do to the tags of `node[1]`.
Where a host returns an `argv_source` as a document, the flags that name the selected instance
give its own list and all others the list that it inherits, and the two are judged apart. A flag
with a plain ordinal still applies on top of a list that the instance gives whole: with `a`
selected, `--cluster-server-a-node[0]-tag[0]=x` and `--cluster-server-node-0-tag[1]=y` in one
such document load `x` and `y`, where `node[0]` in the second flag leaves `x` alone.

A flag for the list without any ordinal, `--cluster-node-0-tag=y`, gives the whole list too: over
the tags `a` and `b`, and over an instance without tags, it leaves `y` alone, stored as `tag[0]`.
Repeated, it gives one element per flag in the order of the flags, and a higher argv layer
replaces the list of a lower one. Beside flags of one layer that spell the instance in brackets,
the elements of those come first, whatever the order of the flags:
`--cluster-node-0-tag=y` with `--cluster-node[0]-tag=z` gives `z` and `y`. One layer uses
one form for a list, so an element ordinal beside such a flag, as in `--cluster-node-0-tag=y`
with `--cluster-node[0]-tag[1]=z`, is refused with `errc::layering_violation`.

An override ranks like its argv layer. When a higher layer supplies the instance, one
around it or the whole list, the override is dropped, even if the slot it names no longer exists.
Every other ordinal out of range is refused.

An override applies once all layers are merged and before any ordinals
[close up](keyed-composition.md#the-three-modes). In a repeated container that
[a selected instance writes into](keyed-composition.md#primary-keyed-containers-without-a-merge-mode)
the two spellings of an ordinal therefore count differently:

- A plain ordinal counts the instances as they load. With `a` selected, over
  `cluster/server/a/node[2]/port=1` and `cluster/server/a/node[4]/port=2`,
  `--cluster-server-node-1-port=9` changes the second node, and
  `--cluster-server-node-2-port=9` is out of range.
- A bracketed ordinal counts as the layers wrote it, in front of a plain one and behind it as
  well. Over the same nodes `--cluster-server-node[4]-port=9` names the second one.

A flag for one element of a leaf list takes the ordinal of the element in brackets only. It names
the same element however the instance around it is spelled. Over
`cluster/node[0]/{label=L, tag[2]=a, tag[5]=b}`, both `--cluster-node-0-tag[2]=p` and
`--cluster-node[0]-tag[2]=p` give the tags `p` and `b`. Over `cluster/node[0]/tag=a` and under a
higher layer's `cluster/node[0]/tag[5]=z`, `tag[1]=p` in either flag gives `a`, `p` and `z`.

An instance that a flag adds by a bracket closes up with the others where the container does. Over
`cluster/server/a/node[0]/{port=1, way[0]/port=2}`, `--cluster-server-node-0-way[5]-port=9`
loads at `way[1]`. A plain ordinal counts the added instance too, whatever the order of the flags
and of the argv sources: beside that flag `--cluster-server-node-0-way-1-via=x` names the new
one, and `--cluster-server-node-0-way-5-via=x` is out of range.

Beside instances [named by ordinal](api-using.md#ordinal-instances), an override that names
none, `--cluster-server-node-0-port=v`, applies in every instance that holds the slot, and is
refused when none does. In one layer an override that names an instance,
`--cluster-server[0]-node-0-port=v`, wins there.

**Completion.** The completion script treats the index position as a digit
wildcard: after the user types `--cluster-node-2`, the sub-path completions
(`-port`, etc.) are offered for any ordinal in the accepted domain. Completion scripts
have no knowledge of the actual instance count at the time they are generated. They
offer the plain ordinal and never a bracket; a repeated leaf is offered without an
ordinal, as `--cluster-tag`. They also offer the field of a repeated container without an
ordinal, `--cluster-node-port`, as `argv::render_template` lists it. No source takes that flag,
so give the ordinal.

`generate_completion` refuses, with `errc::malformed_source`, a space name that is not a single
segment, such as `a/b`, one that does not end at the first delimiter of a flag that it leads, such
as `a-b` under `-` or `a-` under `--`, and an anchor with an ordinal on anything else than a
repeated container or the container with the primary key, so `cluster/node[0]` and
`cluster/server[0]` are good anchors.

Beneath an anchor that leaves out the ordinal of a repeated container above its last segment, such
as `cluster/node/way`, [no flag can name the instance](#flat-replay-and-repeated-anchors), so the
script offers none, and `generate_help` lists none. Give the anchor that ordinal:
`cluster/node[0]/way`. A collection [merged by key](keyed-composition.md#the-merge-key) needs no
ordinal where a flag beneath the anchor states the identifier. With `cluster/route` merged by
`box/id`, the flags beneath `cluster/route/box` are offered, and `--id=r1 --v=9` loads there as an
entry of its own; `--v=9` without an identifier beside it is refused. Nothing is offered where the
collection stands in another repeated container: beneath `cluster/node/route/box` the node has no
name, and the ordinal in `cluster/node[0]/route/box` makes each flag an override, which is
refused because it leaves out the ordinal of the route. Nor is anything offered beneath `cluster/route/box` where the identifier is `id` of the
route, which no flag there can state.

`argv::render_template` follows the same rules. Of what completion offers beneath the anchor it
lists the fields that are registered as elements, so it is empty beneath `cluster/node/way`, and it
refuses the anchors that completion refuses. Completion offers containers as well, such as `--way`,
and paths that only `register_schema` declares, which the template leaves out. An anchor on a field
that is an element, `cluster/mode`, `cluster/node[0]/port` or `cluster/node/port`, has no field
beneath it: the template refuses it, and the script offers nothing.

### Flat replay and repeated anchors

Rendered argv and environment artifacts are overlays over the same structural
base from which the configuration was loaded. They preserve concrete ordinals;
they do not append collection members. With the default argv delimiter, the
corresponding replay forms are:

```text
--cluster-node-0-port=8000  ⇄  cluster/node[0]/port = "8000"
--cluster-node-1-port=8001  ⇄  cluster/node[1]/port = "8001"
--cluster-node-0-tag[0]=a   ⇄  cluster/node[0]/tag[0] = "a"
--cluster-server[0]-host=h  ⇄  cluster/server[0]/host = "h"
```

The argv renderer writes brackets where the ordinal counts the elements of a list or the
instances of the container with the primary key, and a plain ordinal everywhere else. Only a
load tells it which container that is: a configuration built with `config::from_values` has its
lists in brackets and all its containers plain, `--cluster-server-0-host=h` included, which
[no reader takes](#ordinal-segment-rule--repeated-containers) for an instance named by ordinal.

A space that declares no path checks none, so it loads an ordinal on any element, and nothing
tells the reader of a flag that an element repeats: `--a-0-b=1` is the key `a/0/b` there. The
artifact of a configuration that such a space loaded therefore has every ordinal in brackets:
`a[0]/b=1` renders as `--a[0]-b=1`. `recognizer_of` that space takes no flag at all, so read the
artifact without a recognizer.

The argv renderer and source must use the same delimiter and anchor. A
canonical repeated anchor such as `cluster/node` selects every concrete
instance and retains its ordinal in the relative flag: `--0-port=8000`,
`--1-port=8001`. A concrete repeated anchor such as `cluster/node[1]` selects
only that instance and removes the fixed ordinal from the relative flag:
`--port=8001`, which the source reads as `--cluster-node-1-port=8001`.
Environment emission has no anchor setting; it emits exact concrete key paths
such as `cluster/node[1]/port=8001`.

A flag can hold one ordinal in front, that of the last segment of the anchor, and
only a plain one, since a bracket needs a name before it. `argv::render_document` refuses every
other key beneath an anchor that leaves an ordinal out, with `errc::malformed_source`:

| Refused anchor | Key | Use in its place |
|----------------|-----|------------------|
| `cluster/node/way`: an ordinal above the last segment | `cluster/node[0]/way[1]/via` | `cluster/node[0]/way`, or `cluster/node` and above |
| `cluster/server`, which holds the primary key: the ordinal needs a bracket | `cluster/server[0]/host` | `cluster/server[0]`, or `cluster` |
| `a`, loaded in a space that declares no path: the ordinal needs a bracket | `a[0]/b` | `a[0]`, or none |

The anchor `cluster/server` stays good for a selected instance, whose keys have no ordinal
there: `cluster/server/host` renders as `--host=h`.

The artifact of an instance selected by its primary key names no instance in its paths
and gives the key instead: `--cluster-server-name=a --cluster-server-port=80` in argv,
`cluster/server/name=a` and `cluster/server/port=80` in the environment. It replays with
the same selection, within the limits below. With another instance selected it is refused
with `errc::layering_violation`, because the [key field](api-using.md#keying) has to name
the selected one.

The key is there even if no source wrote the key field: `cluster/server/a/port=80` renders
both entries above. A name that a path gives by a reference is rendered as it resolves,
unless it holds the opening of a token, as described below. One that
[finds no value](api-using.md#tree-references), such as an absent target, gives no key
in any format; any other failure of a name fails the load. An anchor that leaves the key
field out, such as `cluster/server/node`, leaves the flag out too, so its artifact cannot
name the instance.

A load does not hold a name that only a path gives against the key field, but the artifact
writes it there. So every renderer refuses, with `errc::malformed_source`, a name with which
the load of the artifact would fail:

- one that the field does not take, since it is not an allowed value, does not convert or
  cannot name an instance, such as the text `x/y` of a reference;
- one whose presence breaks a [constraint group](constraint-groups.md#keys-that-no-source-wrote),
  the validator of a `validate_group` included;
- one that an identity group finds twice, or that as a keyref finds no target.

With at most one of `name` and `alias` allowed in a server, `cluster/server/a/alias=x` loads,
and no renderer writes it, since `cluster/server/name=a` beside the alias would not load. The
message names the key and the name and holds the reason that the load would give. Under an
anchor that leaves the key field out, nothing is refused.

Replay equality is semantic: the exact concrete key set and the stored strings of an artifact
are preserved, with numeric ordinal ordering, except in the cases below and for one key.
Where no source wrote the key field, the configuration has no `cluster/server/name`,
and the one replayed from any of its artifacts does, that one leaf more. Schema
converters rerun and load metadata such as provenance and degradations are
recomputed rather than encoded in the artifact.

That one key can change another value where the flags stand beneath an anchor. The replay
resolves the values that the anchor leaves out anew, with the key among them, and a reference
to the key that fell back before finds the name. With `cluster/label=${rel:server/name ?? "none"}`
and `cluster/server/a/host=h`, the label loads as `none`; over this base the flags beneath
`cluster/server` make it `a`, without an error. The flags beneath `cluster`, or without an
anchor, state the label, so they replay it as `none`.

A stored string that holds the opening of a token, `${`, is refused in every format with
`errc::malformed_source`, because a load would read it as a token: it would expand it to
another string, or fail. This holds for a token that is not complete too, and no character
before the `${` escapes it. A dollar sign alone, two of them and one with a blank before the
brace, `$ {`, are data and are preserved. A load gives such a string where a
[quoted arm](api-using.md#tree-references) holds one: `${rel:none ?? "${rel:host}"}` loads the
text `${rel:host}`. The name of an instance counts as the value of its key field. The argv and
environment renderers refuse a key with the opening of a token as well, since a load refuses
the key, or expands the text where it names an instance. An anchor that leaves the value out refuses nothing.

An overlay cannot say that something in the base is gone. Where the loaded
configuration holds less than the base, or holds it at other ordinals, the replay
holds more than was emitted. It is refused with `errc::schema_violation` if that breaks a rule
of the schema: an instance or a field that comes with it can repeat a `unique` value or
the identifier of an identity group. A leaf list is exempt in both artifacts: its
ordinals run from `0`, so it replaces the [whole list](keyed-composition.md#the-three-modes) of
the base. These three remain:

| Artifact | Base and result | Replay over the base |
|----------|-----------------|----------------------|
| environment | a container of the selected instance [closed up](keyed-composition.md#primary-keyed-containers-without-a-merge-mode): `cluster/server/a/node[2]/label=L` loads `node[0]` | `node[0]` and `node[1]`, both `L`; refused if `label` is `unique` or an identifier |
| argv | a higher layer replaced an instance whole: `node[0]/{label=L, port=1}` under `node[0]/label=N` loads the label alone | `node[0]` with the label `N` and the port `1`, since a flag overrides one field; refused if `port` is `unique` and another node of the result holds `1` |
| environment | a flag changed the identifier of an entry merged by key: `--cluster-route-0-id=r2` over `cluster/route[0]/id=r1` loads `r2` alone | both entries, each with the other fields; refused if a field of theirs is `unique` |

An environment or argv artifact cannot hold an empty container element, such as `<tls/>`
in a document, since the configuration has no key for it. A
[constraint group](constraint-groups.md#absent-containers) that only such an element
satisfies is therefore satisfied by the base alone, as long as its element stays: over a
base without the element the replay is refused. The environment artifact of a repeated
instance that holds other values too replaces that instance whole, and the element goes with
it, so its replay is refused even over the base that it came from. The argv artifact overrides
the fields of the instance, which keeps its element. An XML document holds the element.

These replays are refused:

- an argv artifact holding an instance that a layer above the base added, whose
  plain ordinal is out of range in the base, and one beneath an anchor with the ordinal of
  such an instance, `cluster/server[7]` included;
- an environment artifact holding a collection merged by `merge_mode::unite`, whose
  identifiers the base already introduced;
- an environment artifact of a repeated instance that holds an empty container element beside
  other values, if a constraint group needs that element: the replay is refused with
  `errc::schema_violation`;
- an artifact of a selected instance that holds no key, if it holds a `unique` field that
  another instance of the base states too: it names no instance, so its value counts for
  both. That is an environment or argv artifact of an instance whose name finds no value,
  as `cluster/server/${rel:label}/user=ua` without a `label`, over a base with
  `cluster/server/b/user=ub`, and an argv artifact whose anchor leaves the key field out.
  Write the key field in the base before you render the first, and move the anchor up for
  the second.

An XML document emitted from the configuration needs no base: load it in place of
the base, and select an instance by its resolved name. The document of an instance whose
name finds no value holds no key: load it without a selection, which gives the same
configuration, since one is refused with `errc::invalid_selection`. Keyed instances named
by ordinal have no XML form, and `xml::render_document` refuses an instance whose key field
stands at the root of the keyspace.

## Multi-space CLI addressing

When a process hosts more than one independently-declared configuration space
(e.g. a core space and a plug-in space), `multispace_argv_source` partitions
one token vector across them by the flag's **first path segment**:

```
--alpha-x=1   →  alpha space,  key x = "1"
--beta-y=2    →  beta  space,  key y = "2"
```

### When to use `multispace_argv_source` vs plain `argv_source`

Use `argv_source` when the process owns a single logical configuration namespace
and every flag is unambiguously scoped by its path alone.

Use `multispace_argv_source` when flags from two or more independently-sealed
`config_space` objects share a single argv vector and need explicit
disambiguation. The first segment is the *space identity*: it is validated at
the source boundary and stripped before the key enters the keyspace, so each
space's schema operates on its own plain key paths.

### Grammar rule

Every flag submitted to a `multispace_argv_source` view MUST begin with the
registered space name as its first segment:

```
--<space_name><delimiter><rest>=<value>
```

Flags that match no registered space name are a loud pull error naming all
registered spaces. Flags addressed to a different registered space are silently
skipped by the current view (the other view picks them up on its own pull).
A bare flag with only the space name and no sub-segment (e.g. `--alpha`) is
also silently skipped (no inner key remains after stripping).

### Trio invariant extension for named spaces

The trio invariant — emit and completion spell a flag as the source reads it —
extends to named spaces:

```cpp
argv::emit_template(space, out, delimiter, anchor, "alpha");
```
emits `--alpha-x=` for schema key `x` (with default delimiter `-`), which is
the exact token that `multispace_argv_source::for_space("alpha")` parses back.

```cpp
auto script = space.generate_completion(shell::bash, "mytool", delimiter, anchor, "alpha");
if(!script)
    return 1;   // the program name or the space name is no bare command token, or no flag can begin with that space name
```
produces completion entries prefixed with `--alpha-`, matching the same grammar. The
call returns `expected<std::string, error>`: a program name outside the bare-command-token
grammar (opening with a letter, digit or `_`, then letters, digits, `.`, `_`, `-`) is
refused instead of emitted as script text. So is a space name outside it, `a/b` included: the
source routes a flag by its first segment, so the name of a space is one segment. For the same
reason a space name is refused that the delimiter would split, such as `a-b` under `-`: the source
would route its flags to a space `a`.

Both accept `space_name` as their last (defaulted) parameter so existing call
sites without a space name are unaffected.

### Setup example

```cpp
// Register two spaces.
nucleus::multispace_argv_source src(argv_tokens);
src.register_space("alpha").register_space("beta");

// Each view sees only its own flags. A name that was never registered is
// reported as errc::malformed_source, not returned as a view.
auto alpha_view = src.for_space("alpha");
auto beta_view  = src.for_space("beta");
if(!alpha_view || !beta_view)
    return 1;

// Wire schema-coupled recognition.
alpha_view->recognize_with(nucleus::recognizer_of(alpha_space));
beta_view->recognize_with(nucleus::recognizer_of(beta_space));

nucleus::source_stack alpha_stack{nucleus::source_handle(alpha_view.value())};
nucleus::source_stack beta_stack{nucleus::source_handle(beta_view.value())};

auto alpha_cfg = nucleus::load_config(alpha_space, alpha_stack);
auto beta_cfg  = nucleus::load_config(beta_space,  beta_stack);
```

### View lifetime

Views are obtained only through `for_space()`. A view shares the source's tokens
and registered-space list and keeps them alive, so destroying or moving the source
does not invalidate it. A view taken before a move follows the moved-to source,
including spaces registered on it later. A moved-from source behaves as an empty
one: `for_space()` refuses every name until spaces are registered on it again, and
its views then read no tokens.

A copy of a source is independent: spaces registered on the copy do not reach the
original or its views, and the reverse. Copy-assigning into a source replaces the
tokens and spaces that its existing views read. Move-assigning into a source does
not: its existing views keep reading the tokens it held before. Pulling from a
moved-from view reports `errc::unreadable_source`.

## Cross-format identity-envelope table

Every source format expresses space identity through a leading token that is
validated at the source boundary and stripped before the key enters the keyspace.
No ambiguity can arise because the identity check is the *first* operation of
each source's pull.

| Format | Identity token | Example |
|--------|----------------|---------|
| XML document | Root element name (`with_space_name("alpha")`) | `<alpha><x>1</x></alpha>` or `<alpha x="1"/>` → key `x` |
| argv | First flag segment (`multispace_argv_source`) | `--alpha-x=1` → key `x` |
| Env prefix | Environment variable prefix, which the host strips when it fills an `env_source` | `ALPHA_X=1` → key `x` |

In an XML document only the name of the root element is the identity token. Its
attributes are fields of the space, as its children are, apart from `inherit`,
which names the parent document.

Symmetric emission follows the same principle: `xml::emit_template(space, out,
"alpha")` wraps the output in `<alpha>…</alpha>`, and
`xml::emit_document(cfg, space, out, "alpha")` wraps the emitted document in
the same envelope, so
`xml_source::with_space_name("alpha")` can parse the result directly.

## Canonical user-documentation paragraph

Hosts can adapt the following paragraph for their end-user documentation:

> This program accepts configuration flags prefixed with `--<space>-`, where
> `<space>` is the name of the configuration domain being addressed (e.g.
> `--server-host=127.0.0.1` for the `server` space). Flags not prefixed with a
> known domain name are rejected at startup with a message listing the valid
> domain names. You can also supply settings as XML (`<space>` as the root
> element), or as environment variables with an `<SPACE>_` prefix.
