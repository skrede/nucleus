# Changelog

All notable changes to `nucleus` are recorded here. This file is written for the
upgrader: each entry names a change you would not otherwise predict, and why it was
made. A change may turn a previously clean load, build or emit into a failure,
change a resolved value or emitted text without a diagnostic, change an error code,
change what building or installing nucleus does, or stop code that used an API from
compiling; each entry says which. From 0.4.2 on, each release also lists its
additions. Entries describe behavior, not internals.

## 0.4.3 (unreleased)

This release makes nucleus say what it used to pass over. A misspelled path in an instance
that is not selected, a value given twice, a slip in an XML document that hid what follows
it and many artifacts that would not load back now fail and name the place. Layers,
instances named by ordinal and collections merged by key follow one set of rules, and most
uses of a moved-from object return an error where they crashed.

This is a patch release, and it nevertheless refuses inputs that 0.4.2 accepted and
changes some values without a diagnostic. Load each configuration once on 0.4.3 before you
roll it out, with every selection in use, and correct what it refuses. Then compare the
values of each one that has repeated or keyed containers with those of 0.4.2, since a
silent value change shows nowhere else.

The text of messages changed too: UTF-8 and backslashes appear as they are, and what host
code returns stands on one line. A host that matches on messages has to re-check its
patterns: see "Diagnostics". The two lists below hold one line for each entry that refuses
something new or changes a value silently, behind the name of the group where it stands.
What changes in emitted text or in an error code is in the entries alone.

### Newly refused inputs

- Multispace argv views: a pull from a moved-from view.
- Moved-from objects, recognizers and parser factories: an empty parser factory.
- Schema gate, keys and constraints: an undeclared path, also in an unselected instance.
- Schema gate, keys and constraints: a value on a container, the empty string included.
- Schema gate, keys and constraints: an ordinal on an element that does not repeat.
- Schema gate, keys and constraints: keyed instances named by key and by ordinal.
- Schema gate, keys and constraints: one path with both names, `cluster/server[0]/a/host`.
- Schema gate, keys and constraints: a reference to an empty XML element, a CDATA section
  in a container.
- Schema gate, keys and constraints: an undeclared child element `<extend>`.
- Schema gate, keys and constraints: a path without an ordinal through an element that
  repeats through `register_schema`.
- Schema gate, keys and constraints: XML output of a value on a `register_schema`
  container.
- Schema gate, keys and constraints: one value with and without the key in a flat layer.
- Schema gate, keys and constraints: one list with and without ordinals in a layer.
- Schema gate, keys and constraints: a reference behind a gap in a list, `${rel:tag[2]}`.
- Schema gate, keys and constraints: a reference to a list element that a flag removed.
- Schema gate, keys and constraints: a reference to `way[5]`, which a flag added.
- Schema gate, keys and constraints: `--cluster-server-node[1]-way-0-via` without a
  `node[1]` in the layers.
- Schema gate, keys and constraints: `way-5` beside a flag that adds `way[5]`.
- Schema gate, keys and constraints: flags beneath the anchor `cluster/node[5]` without
  such a node, or `cluster/server/a/node[0]`.
- Schema gate, keys and constraints: a flag without an inner ordinal,
  `--cluster-node-0-way-via`.
- Schema gate, keys and constraints: `route-2` beside a flag that adds `route[2]`, merged
  by key.
- Schema gate, keys and constraints: a plain ordinal with a leading zero, `00` or `01`.
- Schema gate, keys and constraints: `cluster/server/route/0/port` without the merge key,
  not from argv.
- Schema gate, keys and constraints: a `unique` value that a layer with the restated key
  no longer hides.
- Schema gate, keys and constraints: `cluster/server/name=b` while `a` is selected.
- Schema gate, keys and constraints: a name in a path that does not resolve, `${env.FOO}`.
- Schema gate, keys and constraints: a repeated container over a declared primary key.
- Schema gate, keys and constraints: a child beneath a `required`, key or `unique`
  element.
- Schema gate, keys and constraints: a group whose bound exceeds its member count.
- Schema gate, keys and constraints: an `exactly` or `at_least` group without its
  container.
- Schema gate, keys and constraints: one `unique` value below a plain level, twice.
- Schema gate, keys and constraints: a `unique` value given twice, once by a reference.
- Schema gate, keys and constraints: a `unique` value that content without a name
  replaces.
- Schema gate, keys and constraints: a `unique` value shared once the scope keeps another
  out.
- Schema gate, keys and constraints: `${rel:server/host}` beside servers named by ordinal.
- Schema gate, keys and constraints: servers named by ordinal that inherit what breaks a
  constraint.
- Schema gate, keys and constraints: a `required` field missing in one server named by
  ordinal.
- Schema gate, keys and constraints: one key value in two servers named by ordinal.
- Schema gate, keys and constraints: `unique` outside every repeated or keyed container.
- Schema gate, keys and constraints: a primary key `a/b`, `x[0]` or equal to a declared
  child.
- Schema gate, keys and constraints: `cluster/server/a/name=b`.
- Schema gate, keys and constraints: an XML primary key `${rel:auth/user}`, with a `/`.
- Schema gate, keys and constraints: an empty primary key or merge key.
- Schema gate, keys and constraints: a derived document that replaces all of an instance
  without `extend`.
- XML reader: text, a character reference or a CDATA section outside the root element.
- XML reader: a NUL character after the root element.
- XML reader: text that is invalid in its encoding, and control characters.
- XML reader: a byte above 0x7F under an encoding that the reader does not know.
- XML reader: a byte above 0x7F behind a malformed XML declaration.
- XML reader: in the DOCTYPE, an attribute list, `%d;`, a conditional section or a stray
  quotation mark.
- XML reader: an XML declaration that is not at the start, and `<?XML`.
- XML reader: `--` inside a comment.
- XML reader: a processing instruction or an XML declaration that ends in `>`.
- XML reader: a `<` inside the value of an attribute.
- XML reader: a bare `&`, `&#0;`, and an entity that XML does not predefine.
- XML reader: a selection of `ab` where the key is `a b`, with a comment around the space.
- XML reader: white space written as a reference, `&#32;`, in a container.
- XML reader: a name given twice in one element, as elements, attribute or key.
- XML reader: a value given in two anonymous instances, or beside an undeclared element
  read as a key.
- XML reader: an empty repeated instance, `<node/>`.
- XML reader: an undeclared attribute, `xmlns` included, on the root in a named space.
- XML reader: an unusable primary key on the root in a named space.
- XML reader: a keyed instance as the root: two of them without a selection, or an
  unusable key.
- XML reader: a primary key `a[b` or `[0]` on the root element.
- XML reader: a misspelled field in two anonymous instances.
- XML reader: a key path longer than 4,096 characters.
- XML reader: `xml_source::pull()` without a projection on repeated siblings.
- Flat emission (argv and env): an instance name that a load would refuse.
- Flat emission (argv and env): a key with a segment of digits only, in argv.
- Flat emission (argv and env): a key or a space name that the delimiter splits, in argv.
- Flat emission (argv and env): an argv anchor without the ordinal of
  `cluster/node[0]/way`.
- Flat emission (argv and env): an argv template at `cluster[0]` or
  `cluster/node[0]/port`.
- Flat emission (argv and env): a value that holds `${`, in every format.
- XML emission: without a space name, a document with no root element or several.
- XML emission: an empty container, rendered with a space that declares it as a leaf.
- XML emission: a value with fields beneath it, and without a schema some ordinals.
- XML emission: a template with a declared path that is no XML name.
- XML emission: a primary key that is empty, `a/b`, `x[0]` or equal to a declared child.
- Shell completion: a space name such as `a/b`, or `a-b` under `-`.
- Tokenizer: substitutions that produce more than 64 MiB in one load.
- Tokenizer: a nested token in an unquoted fallback arm, `?? ${abs:a/b}`.
- Tokenizer: a nested token in a path, `${abs:a/${abs:a/sel} ?? "x"}`.
- Tokenizer: an argument list that was silently dropped, `${emit.f'('x=1)}`.
- Keyed-merge collections: under `unite`, one identifier in an instance and in what it
  inherits.
- Keyed-merge collections: one field of an entry with and without the name of the
  instance, in one layer.
- Keyed-merge collections: a keyed mode without an identity group, without repetition or
  nested in another.
- Keyed-merge collections: a flat field before the first of several identifiers, or twice
  in an instance.
- Keyed-merge collections: entries with and without an ordinal for one collection in one
  layer.
- Keyed-merge collections: a path without the ordinal of a repeated element,
  `output[0]/hop/host`.

### Silent value changes

- Multispace argv views: a view taken before its source was moved from.
- Multispace argv views: a view taken before its source was move-assigned into.
- Schema gate, keys and constraints: an empty XML element on a container, `<tls/>`.
- Schema gate, keys and constraints: a declared child element `<extend>`.
- Schema gate, keys and constraints: content beneath a primary key at the root.
- Schema gate, keys and constraints: anonymous content that a derived document repeats
  under `file_level`.
- Schema gate, keys and constraints: an element that repeats and has only children from
  `register_schema`.
- Schema gate, keys and constraints: `role_of` and `is_repeated_container` for an element
  whose children come from `register_schema`.
- Schema gate, keys and constraints: lists merged by key in the nodes of an anonymous
  instance, which can be lost.
- Schema gate, keys and constraints: fields of `route[0]` that a higher layer leaves out.
- Schema gate, keys and constraints: what `a` inherits beside a list or node of its own.
- Schema gate, keys and constraints: a list given with and without the key, beneath a flag
  that gives it whole.
- Schema gate, keys and constraints: the ordinals of a list with a gap.
- Schema gate, keys and constraints: `tag[1]=z` over a list.
- Schema gate, keys and constraints: `--cluster-node-0-tag[0]=z` over a list.
- Schema gate, keys and constraints: `--cluster-node-0-tag=y` over a node without tags.
- Schema gate, keys and constraints: the place of `way[5]`, which a flag adds.
- Schema gate, keys and constraints: the instance that
  `--cluster-server-node[1]-way-0-via` reaches.
- Schema gate, keys and constraints: flags beneath the anchor `cluster/node[0]`.
- Schema gate, keys and constraints: the place of `route[2]`, merged by key, which a flag
  adds.
- Schema gate, keys and constraints: `cluster/node/0/port` from another source than argv.
- Schema gate, keys and constraints: a flag for an instance that a higher layer gives.
- Schema gate, keys and constraints: a flag in a chain of documents under `file_level`.
- Schema gate, keys and constraints: what `schema_query_context::canonicalize` returns.
- Schema gate, keys and constraints: `cluster/server/host` beside servers named by
  ordinal.
- Schema gate, keys and constraints: a flag without a server beside servers named by
  ordinal.
- Schema gate, keys and constraints: a node of a named instance that a later source gives
  again.
- Schema gate, keys and constraints: the end of an instance under
  `container_open_until_next_strain`.
- XML reader: UTF-8 bytes under a latin1 declaration that 0.4.2 ignored.
- XML reader: white space alone between two parts of a value, `x<!-- c --> <!-- d -->y`.
- XML reader: a declared attribute on the root in a named space.
- XML reader: a second document or a flat source for the keyed instance that is the root.
- Flat emission (argv and env): on replay, a value that falls back where the key is
  missing.
- Keyed-merge collections: later entries that name the selected instance.
- Keyed-merge collections: entries that do not name the selected instance.
- Keyed-merge collections: one field of an entry with and without the name of the
  instance, beneath a layer that replaces the entry.
- Keyed-merge collections: the ordinal of `cluster/server/a/node[3]` that holds only
  entries merged by key.
- Keyed-merge collections: a repeated leaf inside an entry, `output[0]/tag`.
- Keyed-merge collections: the entries in `node[0]` beneath a layer that writes a field of
  `node[0]`.

### Multispace argv views

- **`multispace_argv_source::space_view` can no longer be constructed from a pointer to
  its source.** The public `space_view(const multispace_argv_source *, std::string)`
  constructor is gone, so code that constructs a view directly no longer compiles. Obtain
  views through `for_space()`.
- **A view taken before its source was moved from now pulls the source's flags.** It
  follows the moved-to source, including spaces registered on it later. Under 0.4.2 it
  read the moved-from source and pulled nothing while reporting success &mdash; a silent
  value change.
- **A view no longer reads freed memory, and a moved-from view refuses to pull.** A view
  shares the tokens of its source and keeps them alive; under 0.4.2 pulling from it after
  the source was destroyed was undefined behavior. Pulling from a view that was itself
  moved from now fails with `errc::unreadable_source`. Where the source held no flag,
  0.4.2 pulled nothing without an error, so this turns a previously clean pull into a
  failure; with a flag in it, the pull never returned and used up the memory. Copies have
  defined results as well: see [View lifetime](docs/cli-grammar.md#view-lifetime).
- **Move-assigning into a source no longer changes what its existing views read.** They
  keep the tokens and registered spaces that the source held before the assignment; under
  0.4.2 they read the new ones &mdash; a silent value change. Take new views with
  `for_space()` after the assignment. A copy assignment still reaches existing views.

### Moved-from objects, recognizers and parser factories

- **A moved-from `config_space_builder` now refuses every call that returns a result.**
  Every `register_*` and `install_*` call, `set_registration_policy` and `build()` return
  `errc::sealed_builder` with a message that says the builder was moved from; its counts
  are 0. Under 0.4.2 such a call dereferenced a null pointer, so this turns a crash into a
  failure. See [`config_space_builder`](docs/api-using.md#builder).
- **A moved-from `source_handle` no longer dereferences a null pointer in release
  builds.** `pull()` returns `errc::unreadable_source`, where a release build of 0.4.2
  crashed. Debug builds still assert. This turns a crash into a failure. What the other
  members return is in [`source_stack`](docs/api-using.md#stack).
- **A recognizer from `recognizer_of(space)` no longer reads freed memory when its space
  is reassigned or destroyed.** It keeps the state of the space it was taken from alive
  and always answers for that schema; under 0.4.2 using it afterwards was undefined
  behavior. It does not follow a reassignment: take a new recognizer from the space. See
  [`config_space`](docs/api-using.md#space).
- **`extension_registry::claim` now refuses an empty parser factory.** It returns
  `errc::rejected_registration` and claims nothing. 0.4.2 accepted it, and opening a
  matching file later threw `std::bad_function_call`. This turns a previously accepted
  registration into a failure.
- **A moved-from `config_space` now refuses to load.** `load_config` and
  `check_capabilities` return `errc::sealed_builder` with a message that says the space
  was moved from, also for a copy of it, and so does `build()` on the builder that its
  `expand()` returns. Under 0.4.2 each dereferenced a null pointer, so this turns a crash
  into a failure. Every other member reads it as an empty space: see
  [`config_space`](docs/api-using.md#space).
- **`config_space` now holds its state through a shared pointer.** Its size and layout
  change, so this is an ABI change: rebuild against 0.4.3. All default-constructed spaces
  share one immutable state and all moved-from spaces another. Copies stay deep, and a
  move still cannot throw.

### Schema gate, keys and constraints

- **An undeclared path now fails the load wherever it stands.** `errc::schema_violation`
  names it also in an instance that is not selected, in one that a higher layer replaces,
  in content that the scope policy drops, and for an empty XML element. Exactly one
  segment beneath a primary-keyed container is read as the key; what follows it has to be
  declared. 0.4.2 refused an undeclared path only where it reached the result and dropped
  it otherwise. Beneath a selected key it dropped the segment alone, so
  `cluster/server/a/x/port` set `cluster/server/port`, and the misspelled
  `cluster/server/a/prot` set `cluster/server`. This turns a previously clean load into a
  failure. Correct the path, or declare the element.

  A configuration that several machines share now fails on all of them for a misspelling
  in one instance. Load it once on 0.4.3 and correct every path that the message lists
  before you roll it out. See [`load_config()`](docs/api-using.md#load).
- **A value on a container is now refused.** `cluster/server=80` fails the load with
  `errc::schema_violation` when anything is declared beneath `cluster/server`, and so do
  the empty `cluster/server=""`, the flag and `<server>80</server>`. This covers instances
  that are not selected, and those of a collection merged by key. 0.4.2 stored the value
  beside the container's children. This turns a previously clean load into a failure.
  Remove the value, or move it to a declared field.
- **An ordinal on an element that does not repeat is now refused.**
  `cluster/server/a/name[0]` and `cluster[0]/mode` fail the load with
  `errc::schema_violation` naming the path and the element. 0.4.2 loaded such a path, and
  the ordinal hid a primary key, a `unique` field or a member of a constraint group from
  its check. This turns a previously clean load into a failure. Drop the ordinal, or
  register the element with `repeated_element`. A path that only `register_schema`
  declares does not repeat, so two schemas need a change:
  - `register_schema("tags")` with `tags[0]` and `tags[1]`: register `tags` with
    `repeated_element` instead.
  - `register_schema("cluster/node/port")` with `cluster/node[0]/port`: keep that path and
    add `repeated_element("node", anchor::keyspace("cluster"))`.

  See [Repeated elements](docs/api-using.md#repeated-elements).
- **One load now names the instances of a primary-keyed container one way.** Either by
  key, `cluster/server/a/port`, or by ordinal, `cluster/server[0]/host`. A load that does
  both fails with `errc::schema_violation` naming the two paths, whatever sources they
  come from, and the key field counts as a name too: `--cluster-server-name=a` cannot
  stand beside `cluster/server[0]/host`. 0.4.2 loaded both instances. This turns a
  previously clean load into a failure. Name all of them one way. See [Instances named by
  ordinal](docs/api-using.md#ordinal-instances).
- **A path that names one instance by ordinal and by key is now refused.**
  `cluster/server[0]/a/host`, and the flag `--cluster-server[0]-1-host=1`, fail the load
  with `errc::schema_violation`. 0.4.2 loaded the value at the path as written, a key that
  no read of a declared field finds. This turns a previously clean load into a failure.
  Use one of the two names.
- **An empty XML element on a declared container now stores nothing.** `<tls/>`, or one
  that holds only white space or comments, put the empty string at
  `cluster/server/auth/tls`; the key is now absent &mdash; a silent value change. On a
  leaf such an element is still the empty string, and constraint groups still count the
  container as present. See [Absent
  containers](docs/constraint-groups.md#absent-containers) and
  [`xml_source`](docs/api-implementations.md#xml_source). The consequences:
  - A tree reference finds no target there. With a fallback arm it gives the fallback in
    place of the empty string, without a diagnostic. Without one the load fails with
    `errc::unresolved_token`, which turns a previously clean load into a failure.
  - A CDATA section, even an empty one, is a value and is refused on a container with
    `errc::schema_violation`, where 0.4.2 stored the empty string. A document source of
    your own reports an empty element with the new `value::empty_element()`.
  - `<server/>` on the container with the primary key is not present for a group, where
    0.4.2 counted it. A group that needs it refuses the load with
    `errc::schema_violation`.
  - An identity group no longer counts `<r><tls/></r>` as a member that lacks its
    identifier, which turns a failure into a clean load.
  - A repeated instance of a later source that holds only empty containers joins the
    instance at its ordinal and no longer replaces it. `<node><auth/></node>` above two
    nodes with ports loads both ports, where 0.4.2 lost the first, or refused the load if
    `port` is required. A group sees the elements of both, so under `exactly(1)` of `tls`
    and `plain`, `<node><plain/></node>` above `<node><tls><ca>c</ca></tls></node>` is
    refused with `errc::schema_violation`.
  - Under `container_open_until_next_strain` the element no longer hides what a source
    outside the scope displaced. With `<tls><ca>c</ca></tls>` in the selected server `a`,
    `<tls/>` in `a` in two later sources, and then a source that adds a server `b` and
    gives `a` another `ca`, the load gives `ca=c`, where 0.4.2 had no `ca`.
  - An environment or argv artifact has no line for the element, where 0.4.2 wrote an
    empty value &mdash; changed emitted text without a diagnostic. The environment
    artifact of a repeated instance that also holds a value can therefore fail the group
    on replay. Use the argv artifact or the XML document: see [Flat
    replay](docs/cli-grammar.md#flat-replay-and-repeated-anchors).
- **An XML child element named `extend` of a repeated instance is now read like any other
  element.** Only the attribute `extend=` is grammar. 0.4.2 dropped
  `<node><extend>x</extend></node>` without an error. It is now refused with
  `errc::schema_violation` when the schema does not declare it, which turns a previously
  clean load into a failure, and stored when the schema does &mdash; a silent value
  change.
- **A load with several faults can report another error code.** Paths are judged before
  values, the selection and the errors of later sources. An undeclared path now returns
  `errc::schema_violation` where the same load returned `errc::invalid_selection` for a
  selection that matches nothing, `errc::unresolved_token` for an unknown token, or
  `errc::malformed_source` for a missing ordinal or for a later document that does not
  parse. A malformed path beside an unknown token returns `errc::malformed_source`. These
  are changed error codes: each of these loads failed under 0.4.2 too. See
  [`load_config()`](docs/api-using.md#load).
- **Content beneath a primary key anchored at the root is now kept.** `a/name` and
  `a/port` load as `name` and `port`; under 0.4.2 the load succeeded and the result was
  empty &mdash; a silent value change.
- **Content the `file_level` policy excludes no longer erases what an anonymous instance
  supplied.** Take a base document with `<server><host>h1</host></server>` beside a named
  server, and a derived document with `<server><host>h2</host></server>`. Selecting the
  named server now loads `host` as `h1`; the result of 0.4.2 held no `host`, and no error
  said so &mdash; a silent value change. Repeated leaves and repeated containers of an
  anonymous instance are kept the same way.
- **A repeated element whose only children are declared with `register_schema` is now a
  repeated container.** Take a repeated `cluster/node` and
  `register_schema("cluster/node/endpoint/port")`:
  - An XML document keeps every instance, under `cluster/node[0]/endpoint/port` and so on,
    even if there is only one. 0.4.2 loaded `cluster/node/endpoint/port` from the last
    instance &mdash; a silent value change.
  - A flat path without an ordinal, `cluster/node/endpoint/port`, returns
    `errc::malformed_source`, which turns a previously clean load into a failure. Give the
    ordinal.
  - A `unique` field beneath such a child is compared across the instances of a document,
    so a value given twice fails with `errc::schema_violation`, where 0.4.2 loaded it.
  - A constraint group beneath such a child is judged per instance, so `exactly(1)`
    accepts two instances with one member each. This turns a failure into a clean load.
  - A higher layer that addresses an instance replaces it whole, where the fields it did
    not set used to stay, without a diagnostic in either release.
  - A flag such as `--cluster-node-0-endpoint-port=90`, which was refused as undeclared,
    addresses an existing instance. This turns a failure into a clean load. Generated
    completions offer that form beside the plain one.
  - `extend=` on such an element returns `errc::layering_violation`, not
    `errc::malformed_source` &mdash; a changed error code.
- **The query context and the emitters count children declared with `register_schema`.**
  `schema_query_context::role_of` reports a container for an element or a path that has
  only such children, where it reported a leaf, and `is_repeated_container` is true for a
  repeated one &mdash; a silent value change for role selectors. Env and argv templates no
  longer list such a container as a field &mdash; changed emitted text without a
  diagnostic. Rendering an XML document that holds a value on it returns
  `errc::malformed_source`, which turns a previously clean rendering into a failure.
- **An XML document whose anonymous instance holds a repeated container now loads.** Every
  instance keeps its ordinal. 0.4.2 refused such a document with `errc::malformed_source`,
  so this turns a failure into a clean load. The one exception is a container that holds
  nothing but a collection merged by key, which 0.4.2 loaded with other keys: see the next
  entry. When the selected instance holds the same ordinal, its node replaces the
  anonymous one whole: `<server><node><port>80</port><host>h</host></node></server>`
  beside `<server name="a"><node><port>81</port></node></server>` loads
  `cluster/server/node[0]/port` as `81` and no `host`. State every field of the node in
  the named instance.
- **An anonymous node that holds only a collection merged by key keeps its ordinal, and a
  node of the selected instance replaces it with its entries.** Take
  `<server><node><route id="x"/></node></server>` with a repeated `node` and `route`
  merged by `id`. It now loads `cluster/server/node[0]/route[0]/id`. 0.4.2 loaded
  `cluster/server/node/route[0]/id` and put the routes of all nodes into that one list
  &mdash; a silent value change.

  Values can be lost here. Beside a node of the selected instance, as in
  `<server name="a"><node><label>l</label></node></server>`, the routes of the anonymous
  one are gone without an error; 0.4.2 kept them in the result. Repeat them in the node of
  the named instance. Two such nodes with one identifier load now, where 0.4.2 refused the
  duplicate with `errc::layering_violation`, which turns a failure into a clean load.
- **A layer now replaces an instance inside the selected one whole.** With `a` selected,
  `cluster/server/a/route[0]/{port=80, method=get}` under a later source's
  `cluster/server/route[0]/method=patch` loads `route[0]` with the method `patch` alone,
  as outside a selected instance. 0.4.2 loaded `port=80` beside `method=patch` &mdash; a
  silent value change. The same holds with the key in the higher source and not in the
  lower one. Give every field in the higher layer, or override one on the command line,
  `--cluster-server-route-0-method=patch`, which keeps the others. The argv artifact of
  such a load brings the `port=80` back over the base: see [Flat
  replay](docs/cli-grammar.md#flat-replay-and-repeated-anchors).
- **A repeated instance of the named instance, or a leaf list it gives whole, now replaces
  the inherited one whole.** `<server><tag>x</tag><tag>y</tag></server>` beside
  `<server name="a"><tag>z</tag></server>` loads the one tag `z` for `a`; 0.4.2 loaded `z`
  and `y` &mdash; a silent value change. Of a repeated container the same holds between
  two layers: `cluster/server/a/route[0]/method=patch` over
  `cluster/server/route[0]/port=80` no longer inherits the port. What the named instance
  does not address is inherited as before. Repeat in it every value that it should keep.
  See [Keying model](docs/api-using.md#keying).
- **A flat layer that gives one value of a repeated instance both with and without the key
  is now refused.** `cluster/server/a/route[0]/port=1` with
  `cluster/server/route[0]/port=2` in one runtime, environment or argv layer fails the
  load with `errc::layering_violation`, and so does one leaf list in both forms,
  `cluster/server/a/tag=x` with `cluster/server/tag=y`. 0.4.2 loaded the value with the
  key, followed by what a longer second list held beyond it. This turns a previously clean
  load into a failure. Use one form for the value.

  Only a pair that the selected instance would load is refused, so a layer may pass with
  one selection and fail with another: see [Keying model](docs/api-using.md#keying). Nor
  is a list that a higher layer gives whole: `--cluster-server-node-0-tag[0]=z` over such
  a pair loads `z` alone, where 0.4.2 added an element of the lower list &mdash; a silent
  value change.
- **A layer that gives one leaf list both with ordinals and without is now refused.**
  `cluster/node[0]/tag[0]=a` with `cluster/node[0]/tag=b` fails the load with
  `errc::layering_violation` quoting both entries, in either order and at any ordinals,
  and so do two such flags. Under 0.4.2 the later one took `tag[0]` and the other was lost
  without an error; at another ordinal both loaded. This turns a previously clean load
  into a failure. Use one form for a list within a layer: see [The three
  modes](docs/keyed-composition.md#the-three-modes). Inside an element merged by key 0.4.2
  refused the mix with `errc::schema_violation` &mdash; a changed error code.
- **A resolved leaf list no longer has a gap.** Its elements close up in the order of
  their ordinals after the last layer. `cluster/node[0]/tag[2]=z` alone loads at `tag[0]`,
  and over a lower `cluster/node[0]/tag=a` it loads the tags `a` and `z`. 0.4.2 loaded `z`
  at `tag[2]` both times, the second time without `a` &mdash; a silent value change.
  `${rel:tag[2]}` in that node now fails the load with `errc::unresolved_token`, which
  turns a previously clean load into a failure. Read the list with `get_all`, or by its
  position. See [The three modes](docs/keyed-composition.md#the-three-modes).
- **Ordinals on a list that leave one out now replace single elements.** Over the tags `a`
  and `b` of `cluster/node[0]`, a layer's `cluster/node[0]/tag[1]=z` loads `a` and `z`.
  0.4.2 replaced the whole list and loaded `z` alone &mdash; a silent value change.
  Ordinals that run from `0` without a gap replace the whole list as before. To replace
  it, number it from `0` or write it without ordinals: see [The three
  modes](docs/keyed-composition.md#the-three-modes).
- **A flag behind a plain ordinal now replaces a whole list by ordinals that run from
  `0`.** Over the tags `a` and `b` of `cluster/node[0]`, `--cluster-node-0-tag[0]=z` loads
  `z` alone. 0.4.2 loaded `z` and `b` &mdash; a silent value change. The same holds in a
  selected instance, and in an element merged by key whose list was written with ordinals.
  A reference to an element that is gone, such as `${rel:node[0]/tag[1]}` in
  `cluster/label`, now fails the load with `errc::unresolved_token`, which turns a
  previously clean load into a failure. Give the other elements too,
  `--cluster-node-0-tag[1]=b`, to keep them. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **A flag without an element ordinal now gives a list behind a plain ordinal whole.**
  Over the tags `a` and `b` of `cluster/node[0]`, `--cluster-node-0-tag=y` loads `y`
  alone, where 0.4.2 refused it with `errc::schema_violation`, so this turns a failure
  into a clean load. Over an instance without tags the values of a repeated flag are now
  at `tag[0]`, `tag[1]` and so on; 0.4.2 kept the last one, at `cluster/node[0]/tag`
  without an ordinal &mdash; a silent value change. Read the list by its ordinals. An
  element ordinal beside such a flag is refused as before, now with
  `errc::layering_violation` &mdash; a changed error code. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **An instance that a flag adds behind a plain ordinal now closes up with the others.**
  This concerns a repeated container that the selected instance writes into. Over
  `cluster/server/a/node[0]/{port=1, way[0]/port=2}`,
  `--cluster-server-node-0-way[5]-port=9` loads at `way[1]`, where 0.4.2 loaded it at
  `way[5]` &mdash; a silent value change. A reference to `way[5]` in that node now fails
  with `errc::unresolved_token`, which turns a previously clean load into a failure. Read
  the instances in their order. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **A bracketed ordinal in a flag with a plain one now counts a container as the layers
  wrote it.** This concerns the same containers. Over `way[0]` and `way[3]` in
  `cluster/server/a/node[0]`, `--cluster-server-node-0-way[3]-via=x` sets a field of the
  second way, where 0.4.2 added a third, and `way[1]` adds one between the two, where
  0.4.2 set the second. Over a `way[0]` in each of `node[1]` and `node[2]`,
  `--cluster-server-node[1]-way-0-via=x` reaches the first node, where 0.4.2 reached the
  second. All three are silent value changes. Over `node[2]` and `node[4]` that flag is
  now refused with `errc::schema_violation` as out of range, which turns a previously
  clean load into a failure, and one with `node[4]` loads, which turns a failure into a
  clean load. Put the ordinal that the layers wrote in the brackets, or use plain ones:
  see [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **A plain ordinal now finds an instance that another flag adds, whatever their order.**
  Over `cluster/server/a/node[0]/{port=1, way[0]/via=v}`,
  `--cluster-server-node-0-way[5]-via=w` adds a second way, and
  `--cluster-server-node-0-way-1-via=x` sets it. 0.4.2 refused the second flag with
  `errc::schema_violation` as out of range, outside a selected instance only in front of
  the first one, so this turns a failure into a clean load. A plain ordinal that repeats
  the bracketed one, `way-5`, is now refused as out of range, where 0.4.2 loaded it, which
  turns a previously clean load into a failure. Write the position at which the instance
  loads, `way-1`.
- **An `argv_source` with `recognizer_of(space)` now accepts an ordinal in brackets.**
  `--cluster-node[0]-port=9`, `--cluster-tag[0]=a`, `--cluster-node-0-tag[0]=a` and
  `--cluster-server[0]-host=h` load what they load without the recognizer. 0.4.2 refused
  every flag with a bracket as unknown, with `errc::schema_violation`, so this turns a
  failure into a clean load. A bracket replaces `node[0]` whole or adds an instance, where
  the plain `--cluster-node-0-port=9` changes the port alone: see [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **An ordinal in the anchor of an argv source now addresses the instance that exists.**
  Under `anchor_at` with `cluster/node[0]`, `--port=9` changes the port of that node and
  keeps its other fields, for an `argv_source` and for a view of a
  `multispace_argv_source`. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers). With
  `recognizer_of(space)`, 0.4.2 refused every flag beneath such an anchor with
  `errc::schema_violation`, so this turns a failure into a clean load. Without a
  recognizer:
  - 0.4.2 replaced the node whole, so the port alone was left of it &mdash; a silent value
    change.
  - 0.4.2 merged a collection inside the node by its key, where the flags now override its
    entries. Over the entry `{id=a, v=1}` of `cluster/node/route`, merged by `id`,
    `--route[0]-id=r` added an entry `r`; it now loads `{id=r, v=1}` alone &mdash; a
    silent value change. Nor is an entry kept where a layer above the flags gives the same
    bracket. To merge by the key as before, spell the whole path without the anchor,
    `--cluster-node[0]-route[0]-id=r`. Under `merge_mode::replace_by_key`,
    `--route[7]-id=a` changed the entry `a` and is now refused with
    `errc::schema_violation` as not unique.
  - Beneath an ordinal that no instance has, `cluster/node[5]` or `cluster/server[7]`,
    0.4.2 added the instance. The flag is now refused with `errc::schema_violation` as out
    of range. Spell the bracket in the flag itself: `--cluster-node[5]-port=9`.
  - Beneath an ordinal behind a key, `cluster/server/a/node[0]`, every flag is now refused
    as out of range, where 0.4.2 took it without an error. Select `a` and anchor at
    `cluster/server/node[0]`.

  Each of these refusals turns a previously clean load into a failure.
- **An argv flag that overrides a field and leaves out the ordinal of an inner repeated
  container is now refused.** Over `cluster/node[0]/port=1`, where `cluster/node/way`
  repeats too, `--cluster-node-0-way-via=x` returns `errc::malformed_source` naming
  `cluster/node/way`. 0.4.2 stored `cluster/node[0]/way/via`, a key without the ordinal,
  also beside a `way[0]` of the node; it refused the flag, with `errc::schema_violation`,
  only where that `way` gave the same field. This turns a previously clean load into a
  failure. Write `--cluster-node-0-way-0-via=x`, or `way[0]` to add one. A collection
  merged by key is no exception. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **An entry that an argv flag adds to a collection merged by key no longer leaves a
  gap.** Over `cluster/node[0]/port=1`, where `cluster/node/route` merges by `id`,
  `--cluster-node-0-route[2]-id=r1` loads `route[0]`, where 0.4.2 loaded `route[2]`
  &mdash; a silent value change. A plain ordinal counts the entry at its new place, so
  `--cluster-node-0-route-2-v=9` beside it is refused as out of range, which turns a
  previously clean load into a failure. Read and count the entry at the next free ordinal.
  See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **`argv_source` and the views of `multispace_argv_source` have a new function,
  `anchor_depth()`.** It gives the number of segments of the anchor. A source with a
  public function of that name counts as an argv source: see [Optional
  affordances](docs/api-extending.md#affordances).
- **A plain ordinal with a leading zero is now refused, from every source.**
  `--cluster-node-00-port=9` and `--cluster-node-01-port=9` are unknown flags for an
  `argv_source` with the recognizer, `errc::schema_violation`. Without it, and for
  `cluster/node/01/port` from another source, the load returns `errc::malformed_source`
  naming the segment. Under 0.4.2 `00` named the first instance and `01` the second. This
  turns a previously clean load into a failure. Write the ordinal without the zero. The
  generated bash and zsh completions no longer complete a flag behind such an ordinal.
- **A plain ordinal overrides one field only when argv writes it.** From a runtime or
  environment source, or a source of your own, `cluster/node/0/port=9` now names the
  instance as `cluster/node[0]/port=9` does and replaces it whole: over
  `node[0]/{label=L, port=1}` it loads the port `9` alone, where 0.4.2 kept the label
  &mdash; a silent value change. Give every field of the instance, or hand the tokens to
  `argv_source`. Which sources count as argv is in [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
  - An ordinal that no instance has adds one, so `cluster/node/7/port=9` loads `node[7]`,
    and an entry below a named instance, `cluster/server/a/route/0/method`, obeys the
    scope policy. 0.4.2 refused both as out of range, so this turns a failure into a clean
    load. Check the ordinal where the source is written.
  - A collection merged by key follows its rules. `cluster/server/route/0/port=9` alone is
    refused with `errc::schema_violation` for the missing `id`; an `id` that a lower layer
    holds, under `merge_mode::unite`, and `route/0/id` beside `route/id` in one layer,
    with `errc::layering_violation`. 0.4.2 patched the instance at that position. This
    turns a previously clean load into a failure. Give the identifier with the fields, or
    patch by `argv_source`.
  - A second ordinal for one container, `cluster/node[0]/4294967296/port`, returns
    `errc::schema_violation` also where it is above 4294967295, where 0.4.2 returned
    `errc::malformed_source` &mdash; a changed error code.
- **A command-line override no longer enters an instance that a higher layer supplies.**
  Over `route[0]/{port=80, method=get}`, the flag `--cluster-server-route-0-method=patch`
  and a layer above it that gives `route[0]/port=20` load port `20` alone. 0.4.2 put the
  method `patch` into the replaced instance &mdash; a silent value change. The same holds
  outside a selected instance, for an element merged by key and for a list that the higher
  layer gives whole. Where that layer replaces an instance around the slot, 0.4.2 refused
  the flag with `errc::schema_violation` as out of range; it is dropped now, which turns a
  failure into a clean load. Put the argv source above that layer, or give the value in
  it. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **An override in a document of an inheritance chain now obeys `file_level`.** This
  concerns a host whose `make_document` returns an `argv_source`. With
  `--cluster-node-0-port=9` as the derived document, over a base that defines the selected
  instance and `cluster/node[0]/port=1`, the load gives port `1`, where 0.4.2 gave `9`
  &mdash; a silent value change. An ordinal that no instance has is dropped there, where
  it was refused, which turns a failure into a clean load. To keep the override, put the
  argv source on the source stack.
- **A flat source may now restate the key of the selected instance.** With `a` selected,
  `--cluster-server-name=a` over `cluster/server/a/name=a` loads, and the key keeps the
  origin of the instance. 0.4.2 refused it with `errc::layering_violation`, so the argv
  artifact of a named instance did not replay over its base. This turns a failure into a
  clean load. See [Keying model](docs/api-using.md#keying).
  - A layer that restates the key gives the other instances nothing, also where the key is
    a reference. Over `cluster/label=a` and `cluster/server/b/node[0]/port=9`, a layer
    with `cluster/server/name=${abs:cluster/label}` and `cluster/server/node[0]/port=5`
    leaves `b` the port `9`. With a `unique` user,
    `cluster/server/b/user=${rel:node[0]/port}` beside `cluster/server/a/user=9` is
    therefore a duplicate and fails the load with `errc::layering_violation`. The same
    holds for a document that `strain_scope_policy::file_level` keeps out of `a`. 0.4.2
    loaded both, so this turns a previously clean load into a failure. Give the two
    instances different values.
  - An environment or argv artifact without the key is refused the same way over a base in
    which another server states the same `unique` value, where 0.4.2 loaded it. Artifacts
    of this release hold the key; render those that 0.4.2 wrote again.
  - A load that selects an instance whose key no source wrote checks its content a second
    time, with the key in it. A host validator therefore runs twice in such a load and not
    once, so one that counts its calls or changes anything gives another result without a
    diagnostic: see [Keys that no source
    wrote](docs/constraint-groups.md#keys-that-no-source-wrote).
- **A flat key field that names another instance than the selected one is now refused.**
  With `a` selected, `cluster/server/name=b` in a higher, the same or a lower layer fails
  the load with `errc::layering_violation`. 0.4.2 loaded `a` with the name `b` where the
  instance does not write the field itself, and dropped a `b` that did not rank higher
  where it does. This turns a previously clean load into a failure. Leave the entry out,
  or select the instance that it names. A reference is compared once it is resolved: see
  [Keying model](docs/api-using.md#keying). Against 0.4.2 this means:
  - Beside an instance that writes the field itself, a reference in the same or a lower
    layer that names another instance fails with `errc::layering_violation`, and one that
    does not resolve with `errc::unresolved_token`; 0.4.2 dropped both without an error.
    In a higher layer `cluster/server/name=${rel:host}` loads when the host is `a`, which
    turns a failure into a clean load, and one that does not resolve returns
    `errc::unresolved_token` instead of `errc::layering_violation` &mdash; a changed error
    code.
  - Where only the paths name the instance, a field that resolves to another name fails
    with `errc::schema_violation`. A name in a path that is a reference,
    `cluster/server/${rel:host}/host=web`, is resolved for the comparison, and fails with
    `errc::unresolved_token` if its target is absent. 0.4.2 compared none of these.
  - The comparison is charged to the substitution budget of the load, on top of what the
    value costs. A load that used up the default budget of 10000 under 0.4.2 and gives
    such a key field now fails with `errc::unresolved_token`. Raise
    `load_options::expansion_budget`.
- **An instance name that only a path gives now has to resolve, unless its target is
  absent.** `cluster/server/${rel:port ?? ${rel:user}}/port=1`, with its nested token,
  fails the load with `errc::unresolved_token`, and so does a name that does not parse,
  one with an unknown category, and one for which a tree tokenizer of the host fails other
  than with `resolve_errc::missing_field`. A path is not expanded, so a first-pass token
  is an unknown category there: `cluster/server/${env.FOO}/host=web` fails. 0.4.2 loaded
  each of them and left the instance without its name. This turns a previously clean load
  into a failure. Write the name itself in the path, or quote the whole arm that holds a
  nested token. See [Tree references](docs/api-using.md#tree-references).
- **The query context canonicalizes a path by the schema's rule.**
  `schema_query_context::canonicalize` now recognizes a path declared through
  `register_schema` and keeps an undeclared segment after the key:
  `cluster/server/a/extra/deep` gives `cluster/server/extra/deep`, where 0.4.2 gave
  `cluster/server` &mdash; a silent value change. The constructor takes a
  `schema_projection` as its third argument, before the identity groups. This is an API
  change: code that constructs the context itself no longer compiles, while
  `config_space::query_context()` is unaffected. `schema_projection` gained the matching
  `canonical()` and a constructor from the declared nodes.
- **An identity group anchored at the root can now be registered.** Its collection merges
  by key and keyrefs resolve against it. Under 0.4.2 `register_identity_group` returned
  `errc::rejected_registration`, claiming that a declared identifier field was missing, so
  this turns a failure into an accepted registration.
- **A repeated container over an already declared primary key is now refused.**
  `register_element` returns `errc::rejected_registration` naming both. 0.4.2 refused only
  the other order, so this turns a previously accepted registration into a failure. Make
  the container non-repeated, or move the primary key out from under it.
- **An element that has to carry a value can no longer have a child.** Declaring anything
  beneath a `required` element, a primary key or a `unique` element returns
  `errc::rejected_registration`, in either order and by `register_element` and
  `register_schema` alike, since a container carries no value. This turns a previously
  accepted registration into a failure.
  - 0.4.2 accepted a `required` element with a child declared by `register_schema` and
    never found it satisfied. Set `required` on the fields beneath it.
  - It accepted a primary key with a child, and the documents loaded. Declare the child
    beside the key, `cluster/server/label` instead of `cluster/server/name/label`.
  - It accepted a `unique` element with a child and compared only empty elements. Put
    `unique` on the field that carries the value, `cluster/server/auth/user` instead of
    `cluster/server/auth`.
- **A constraint group whose bound exceeds its member count is now refused.**
  `register_constraint_group` returns `errc::rejected_registration` when `exactly(n)` or
  `at_least(n)` asks for more members than the group declares; for a `choice` each option
  counts as one. 0.4.2 accepted the group, and no instance of its container could satisfy
  it. This turns a previously accepted registration into a failure. Lower the bound, or
  add the missing members.
- **An `exactly` or `at_least` group is now enforced when its container is absent.** A
  group on `server/auth` that no source mentions fails the load with
  `errc::schema_violation`; 0.4.2 checked nothing there. This turns a previously clean
  load into a failure. Supply a member, or anchor the group at or below a repeated or
  keyed container, where a missing instance is not checked. On which instances a group is
  checked is in [Absent containers](docs/constraint-groups.md#absent-containers).
  `at_most` and `validate_group` still look at a present container only.
- **An `exactly` or `at_least` group at a root that holds the primary key now accepts an
  empty load.** With no key present there is no instance to check; under 0.4.2 the load
  failed with `errc::schema_violation`. This turns a failure into a clean load.
- **A `unique` field below a plain level is now compared across instances.**
  `node[0]/endpoint/port` and `node[1]/endpoint/port` with one value fail the load with
  `errc::schema_violation`, and `cluster/server/a/profile/name` and
  `cluster/server/b/profile/name` with `errc::layering_violation`, whichever server is
  selected. 0.4.2 compared only a field directly in the repeated or keyed container, so
  this turns a previously clean load into a failure. Give each instance a value of its
  own. See [Keying model](docs/api-using.md#keying).
- **A `unique` value that holds a tree reference is now compared as it resolves.** 0.4.2
  compared primary-keyed instances by the text of the reference. One with `host=1` and
  `user=${rel:host}` beside one with `user=1` now fails the load with
  `errc::layering_violation`, whichever is selected, which turns a previously clean load
  into a failure. Two servers that both hold `user=${rel:host}` load when their hosts
  differ, and so do two with one value into which references copy more than 1 MiB, which
  turns a failure into a clean load. A load with several faults can report such a
  duplicate first, where 0.4.2 returned `errc::schema_violation` for a flag whose ordinal
  is out of range &mdash; a changed error code. See [Keying
  model](docs/api-using.md#keying).
- **A `unique` value is now compared as it loads where content that names no instance
  replaces it.** 0.4.2 compared the own value of a primary-keyed instance even then.
  Beneath a later `cluster/server/user=2`, `cluster/server/a/user=1` and
  `cluster/server/b/user=2` now fail the load with `errc::layering_violation`, since both
  servers load `2`, which turns a previously clean load into a failure. Two servers that
  both state `user=1` load when a source between them replaces only the earlier one, which
  turns a failure into a clean load. Give the value in the instances alone. See [Keying
  model](docs/api-using.md#keying).
- **A `unique` value that the scope policy keeps out of its instance is no longer
  compared.** 0.4.2 compared the highest value written for a primary-keyed instance,
  admitted or not. Under the default policy, `cluster/server/a/user=1` and
  `cluster/server/b/user=1`, followed by a later source's `cluster/server/b/user=2`, now
  fail the load with `errc::layering_violation`, since both servers load `1`, which turns
  a previously clean load into a failure. Give the value in the layer that introduces the
  instance. `a/user=1` and `b/user=2`, followed by `b/user=1`, now load, which turns a
  failure into a clean load. See [Keying model](docs/api-using.md#keying).
- **An instance named by ordinal now inherits the content that names no instance.** With
  `cluster/server/host=h` beside `cluster/server[0]/port=1` and
  `cluster/server[1]/port=2`, both servers load `host=h`, and `cluster/server/host` is no
  longer in the result. 0.4.2 loaded the content as written, and no server had a `host`
  &mdash; a silent value change. Read the value from an instance, or, to keep it out of
  them, give it in those that should hold it. Where an instance holds the same field,
  `cluster/server[0]/host=i`, its own value wins unless the content stands in a higher
  layer; 0.4.2 refused that with `errc::schema_violation`, so this turns a failure into a
  clean load. See [Instances named by ordinal](docs/api-using.md#ordinal-instances).
- **A reference to that content now has to name an instance.** `${rel:server/host}` in
  `cluster/label` found `cluster/server/host` beside `cluster/server[0]/port` under 0.4.2,
  and now fails the load with `errc::unresolved_token`, which turns a previously clean
  load into a failure. Write `${rel:server[0]/host}`. A reference inside the content, such
  as `cluster/server/url=${rel:host}`, reads the instance that inherits it.
- **Constraints now judge an instance named by ordinal with what it inherits.** 0.4.2
  judged each side apart. Each of these fails the load with `errc::schema_violation`,
  which turns a previously clean load into a failure; give the member, or the value, in
  the instances:
  - With `exactly(1)` of `token` and `cert`, `cluster/server/auth/token=t` beside
    `cluster/server[0]/auth/cert=c`.
  - One `unique` value that two servers inherit from `cluster/server/user=u`.
  - With `exactly(1)` of `cert` at `cluster/server/node/tls`,
    `cluster/server/node[0]/tls/cert=c` beside `cluster/server[0]/node[0]/host=h`, which
    replaces the inherited node whole, and an inherited `node[0]` without a `cert`.

  Content that is refused on its own but completed or replaced in every server now loads,
  such as `cluster/server/node[0]/host=h` beside `cluster/server[0]/node[0]/port=1` with a
  required `port`. This turns a failure into a clean load.
- **A command-line override that names no server now reaches the servers named by
  ordinal.** `--cluster-server-node-0-port=5` applies in every `cluster/server[i]` that
  holds `node[0]`, its own or an inherited one. 0.4.2 changed only
  `cluster/server/node[0]`, which no server loaded &mdash; a silent value change &mdash;
  and refused the flag with `errc::schema_violation` when only the servers held such a
  node, which turns a failure into a clean load. To override one server, name it:
  `--cluster-server[0]-node-0-port=5`.
- **A `required` field is now checked on every instance named by ordinal.**
  `cluster/server[0]/port=1` beside `cluster/server[1]/host=h` fails the load with
  `errc::schema_violation` naming `cluster/server[1]/port`. Under 0.4.2 one instance that
  held the field satisfied all of them, so this turns a previously clean load into a
  failure. Supply the field in every instance, or once without naming one: every instance
  inherits `cluster/server/port=1`.
- **Two instances named by ordinal can no longer share a primary-key value.**
  `cluster/server[0]/name=a` beside `cluster/server[1]/name=a` fails the load with
  `errc::schema_violation` naming both paths. 0.4.2 loaded both, so this turns a
  previously clean load into a failure. Give each instance its own key.
- **A nested `unique` field or identifier is now compared within one instance named by
  ordinal.** The same value in `cluster/server[0]/node[0]/user` and
  `cluster/server[1]/node[0]/user`, and the same identifier in an identity group of two
  servers, now load, as they do with servers named by key. 0.4.2 refused each with
  `errc::schema_violation`, so this turns a failure into a clean load.
- **A `unique` element that can never be compared is now refused.**
  `config_space_builder::build()` returns `errc::rejected_registration` naming the element
  when no container at or above it repeats or holds the primary key, and leaves the
  builder usable. 0.4.2 built the space, and the flag did nothing. This turns a previously
  accepted registration into a failure. Declare the field with `element`, or make a
  container above it repeated or keyed.
- **A primary-key value that cannot name an instance is now refused.** One that holds a
  `/`, equals a declared child of its container or is shaped like an ordinal, such as
  `x[0]`, fails the load with `errc::schema_violation`, from every source and in both
  forms, `cluster/server/a/name` and `cluster/server/name`. 0.4.2 loaded such a value from
  a flat source, and with a plain container `tls` in `server` an XML instance named
  `web/tls`, or `tls`, could write its content into another instance without an error.
  This turns a previously clean load into a failure. Rename the instance.

  A value that holds a tree reference is judged once it is resolved, by this rule and the
  next. A document source of your own that writes the key into a path has to refuse such a
  value itself; the new `schema_projection::key_fault()` gives it the reason. See [Keying
  model](docs/api-using.md#keying).
- **A primary-key value that disagrees with the key in its path is now refused.**
  `cluster/server/a/name=b` fails the load with `errc::schema_violation` naming both;
  `cluster/server/a/name=a` still loads. Under 0.4.2 it loaded, and selecting `a` gave the
  name `b`. This turns a previously clean load into a failure. Make the two agree, or
  leave the field out.
- **An XML primary key whose token text holds a `/` is now refused.** The text as written
  becomes the path segment, so `name="${rel:auth/user}"` fails with
  `errc::schema_violation`, whatever it would resolve to. 0.4.2 loaded it under the
  resolved name, so this turns a previously clean load into a failure. Write the key
  literally, or through a token without a `/`, such as `${rel:port}`.
- **Two refusals of a primary-key value report another error code.** Overriding the key of
  the selected instance with an unusable value, such as `--cluster-server-name=port`,
  returned `errc::layering_violation`, and an XML key equal to the name of a repeated
  child returned `errc::malformed_source`. Both return `errc::schema_violation` now
  &mdash; a changed error code. An override that names another instance by a usable value
  still returns `errc::layering_violation`.
- **An empty identity value is now refused.** An empty primary key from a runtime,
  environment or argv source, `cluster/server/name=`, fails the load with
  `errc::schema_violation`, and so does an empty identifier of a collection merged by key
  from any source, as in `<output name=""/>`. 0.4.2 loaded an instance with an empty name,
  for example from an environment variable that was set but empty. This turns a previously
  clean load into a failure. Give the value, or leave the entry out. An empty primary key
  in an XML document, which 0.4.2 refused with `errc::malformed_source`, returns
  `errc::schema_violation` too &mdash; a changed error code.
- **The layer that defines a named instance is now the one that first gave it an entry.**
  Under the default scope policy and `file_level`, `cluster/server/a/node[0]/port=1`,
  followed by a later source's `cluster/server/a/node[0]/port=2`, now loads port `1`.
  0.4.2 loaded `2`: a layer whose every entry a later one replaced no longer counted
  &mdash; a silent value change. To let the later value in, load with
  `strain_scope_policy::container_open_until_next_strain`, or re-open the instance in a
  derived document with `extend="wide"`. See [Keying model](docs/api-using.md#keying).
- **A replacement inside another instance no longer moves the end of an open one.** Under
  `strain_scope_policy::container_open_until_next_strain` the first layer above the
  defining one that gives another instance something new closes the selected one, and a
  value that is only replaced is not new. With `a` selected, `a/port=1, b/node[0]/port=1`,
  then `b/node[0]/port=2`, then `a/port=3` now loads port `3`, where 0.4.2 loaded `1`. The
  end can move the other way too: with `route` merged by `merge_mode::replace_by_key`,
  `a/port=1, b/port=1`, then `b/route[0]/id=x, a/host=h`, then `b/route[0]/id=x` now loads
  without `host` &mdash; a silent value change. To close the instance at a layer, give
  another instance a new entry there; to keep a value in, supply it below that layer.
- **Replacing all of a named instance in a derived document without `extend` is now
  refused.** When a base document holds only `cluster/server/a/node[0]/port=1`, a derived
  one that gives `cluster/server/a/node[0]/port=9` fails the load with
  `errc::layering_violation`, as it does when the base holds anything else. 0.4.2 loaded
  it. This turns a previously clean load into a failure. Declare the `extend` disposition,
  which such a document can now do: 0.4.2 refused it for want of a base. An XML document
  always writes the key of an instance, so it was refused before.

### XML reader

- **Text outside the root element is now refused.** Plain text, a character reference such
  as `&#32;` or a CDATA section, even an empty one, before or after the root element fails
  the load with `errc::malformed_source` naming the line and column. 0.4.2 dropped it
  without a word and refused only a CDATA section with content. This turns a previously
  clean load into a failure. Remove the text, or put it in a comment.
- **A NUL character after the root element is now refused.** The load fails with
  `errc::malformed_source`, in UTF-16 and UTF-32 as in UTF-8. 0.4.2 stopped reading there
  and ignored the NUL and everything after it. This turns a previously clean load into a
  failure. Remove the character and what follows it.
- **Text that is invalid in its encoding, and characters that XML does not allow, are now
  refused.** A byte 01 in a value, the accented letters of a file in windows-1252 that
  declares no encoding, and half a surrogate pair in UTF-16 fail the load with
  `errc::malformed_source` naming the line and column. 0.4.2 loaded the broken text, or
  dropped the half pair. This turns a previously clean load into a failure. Save the file
  as UTF-8, or declare `encoding="ISO-8859-1"` if it is latin1.
- **A document that declares an encoding the reader does not know is now refused if it
  holds a byte above 0x7F.** With any name but `UTF-8`, `UTF8`, `ISO-8859-1` and `latin1`,
  such as `encoding="GBK"`, `windows-1252`, `US-ASCII`, or `UTF-16` on 8-bit text, the
  load fails with `errc::malformed_source` naming the line and column of the first such
  byte. 0.4.2 read the bytes as UTF-8, so two bytes of GBK loaded as a Cyrillic letter.
  This turns a previously clean load into a failure. Save the document as UTF-8 and
  declare that. A document of ASCII alone loads as before.
- **A malformed XML declaration at the start is now refused in a document that holds a
  byte above 0x7F.** Examples are `<?xml version="1.0" Encoding="GBK"?>` and
  `<?xml/ encoding="GBK"?>`. The load fails with `errc::malformed_source` naming the line
  and column of the first such byte. 0.4.2 ignored what it did not know in the declaration
  and read the text as UTF-8. This turns a previously clean load into a failure, also
  where the text is UTF-8, as behind `<?xml version="1.0" foo="1"?>`. Correct the
  declaration, or remove it if the document is UTF-8. See
  [`xml_source`](docs/api-implementations.md#xml_source).
- **A declared latin1 is now also read behind white space, and without quotes.** 0.4.2
  ignored a declaration that follows a blank or an empty line, or that says
  `encoding=latin1`, and read the text as UTF-8. Bytes that are UTF-8 there, contrary to
  the declaration, now load as latin1, so `é` becomes `Ã©` &mdash; a silent value change.
  Declare `UTF-8` if that is what the document holds.
- **Markup in the DOCTYPE that gives or could hide an attribute list is now refused.** An
  attribute list can give an attribute a default, which the reader never applied, so
  `<server/>` behind `<!DOCTYPE server [<!ATTLIST server host CDATA "a">]>` loaded without
  `host`. Each of these fails the load with `errc::malformed_source` naming the line and
  column, where 0.4.2 ignored it, which turns a previously clean load into a failure:
  - An attribute list, `<!ATTLIST`. Write each attribute at its element.
  - A reference to a parameter entity, `%d;`, declared or not. Write the declarations out
    in its place.
  - A conditional section, `<![IGNORE[` or `<![INCLUDE[`. Write what it held at its place.
  - A declaration other than `<!ELEMENT`, `<!ENTITY` and `<!NOTATION`, such as the
    misspelled `<!attlist`, markup or a comment inside a declaration or before the `[`,
    and text between the declarations, such as `% d;`. Correct the name or the text.
  - Quotation marks where XML allows no literal, a literal without white space before it,
    text behind a literal, as in `<!ENTITY n "a"b>`, and a public identifier that holds a
    `<`. Correct them. An odd number of marks was refused before.

  See [`xml_source`](docs/api-implementations.md#xml_source) and
  [Well-formedness](docs/api-implementations.md#well-formedness-and-discovery-stances).
- **An XML declaration that is not at the start of the document is now refused.** Behind a
  comment, a processing instruction, a DOCTYPE, an element or a first declaration, and
  inside an element or a DOCTYPE, `<?xml version="1.0"?>` fails the load with
  `errc::malformed_source` naming its line and column, and so does one written `<?XML`, at
  the start too. 0.4.2 ignored it with its encoding. This turns a previously clean load
  into a failure. Move the declaration to the start, write it in lower case, or remove it.
  One behind white space or a byte order mark still loads.
- **`--` inside a comment is now refused, as XML requires.** `<!-- a -- b -->` and
  `<!------ title ------>` fail the load with `errc::malformed_source` naming the line and
  column of the hyphens, in a DOCTYPE too. In 0.4.2 a comment that ended in `->` by
  mistake reached to the end of the next one, so
  `<server><!-- old -><host>a</host><!-- x --><port>1</port></server>` loaded without
  `host`. This turns a previously clean load into a failure, also where the comment hides
  nothing. End the comment with `-->`, or write its text without `--`.
- **A processing instruction or an XML declaration that ends in `>` is now refused.** A
  name, and then white space or `?>`, has to follow the `<?`; otherwise the load fails
  with `errc::malformed_source` naming the line and column. 0.4.2 read on to the next
  `?>`, so `<server><?note><host>a</host><?q?><port>1</port></server>` loaded without
  `host`, and ignored the encoding of `<?xmlversion="1.0" encoding="GBK"?>`. This turns a
  previously clean load into a failure. End the instruction with `?>`.
  `<?note x><host>a</host><?q?>` is one instruction, as XML defines it, and still hides
  the `host`.
- **A `<` inside the value of an attribute is now refused, as XML requires.** `expr="a<b"`
  fails the load with `errc::malformed_source` naming the line and column. In 0.4.2 a
  value without its closing quotation mark reached to the next one, so
  `<server host="a><port>1</port></server><server host="/>` loaded markup as the `host`.
  This turns a previously clean load into a failure. Write `&lt;`. A `>` there loads as
  before.
- **A `&` is now refused unless it starts a reference that the reader knows.** The reader
  knows the five entities that XML predefines and numeric references to characters that
  XML allows. Anything else fails the load with `errc::malformed_source` naming the line
  and column, in text and in attribute values, which turns a previously clean load into a
  failure:
  - No reference, as in `a & b`, `&foo`, `&#;` and `&#X41;`. 0.4.2 loaded each as literal
    text. Write `&amp;`.
  - A character that XML does not allow, `&#0;`, `&#xD800;` or `&#x110000;`. 0.4.2 loaded
    `a&#0;b` as `a`, and the others as invalid UTF-8. Remove the reference.
  - Any other entity, `&n;`, whether or not the document declares it. 0.4.2 loaded the
    text `&n;`. Write the text that the entity stands for.

  In a CDATA section a `&` is plain text as before. See
  [Well-formedness](docs/api-implementations.md#well-formedness-and-discovery-stances).
- **White space alone between two parts of a value is now kept.**
  `<host>x<!-- c --> <!-- d -->y</host>` loads `x y`, where 0.4.2 loaded `xy` &mdash; a
  silent value change. The same holds beside a processing instruction or a CDATA section,
  and in a primary key: `<name>a<!-- c --> <!-- d -->b</name>` now names `a b`, so a
  selection of `ab` fails with `errc::invalid_selection`, which turns a previously clean
  load into a failure. Remove the white space, or the comments around it. At either end it
  is dropped as before. See
  [Well-formedness](docs/api-implementations.md#well-formedness-and-discovery-stances).
- **White space written as a reference in a container is now refused.** It counts as text,
  like a CDATA section. `<tls>&#32;</tls>` on a declared container fails the load with
  `errc::schema_violation`; 0.4.2 loaded the space as a value of `tls`. Beside a child
  element or an attribute, as in `<cluster>&#32;<host>a</host></cluster>`, alone in a
  repeated container, `<node>&#32;</node>`, and alone in the root of a document in a named
  space, it fails with `errc::malformed_source`; 0.4.2 dropped it without an error. This
  turns a previously clean load into a failure. Remove the reference.
- **A name given twice in one element is now refused.** The load fails with
  `errc::malformed_source` under every schema, an empty one included, and names both
  places: `'server/host' is given twice, at line 3, column 5 and line 9, column 5`. This
  turns a previously clean load into a failure, also where the two values are equal. Keep
  one of the two. See [`xml_source`](docs/api-implementations.md#xml_source).
  - Two elements, such as two `<host>` in one `<server>`. 0.4.2 loaded the last value, and
    took the fields of two containers together, so two `<tls>` are refused even when they
    share no field. Register the element with `repeated_element` if it is a list.
  - An attribute beside a child element of its name,
    `<server host="a"><host>b</host></server>`. 0.4.2 loaded the child's value and dropped
    the attribute. A repeated leaf is no exception: 0.4.2 loaded
    `<cluster tag="a"><tag>b</tag></cluster>` as two values, so write each value as a
    child.
  - A primary key, as an attribute and a child or as two children. 0.4.2 took the
    attribute, or else the first child, and dropped the other.

  An attribute given twice was refused before too; its message now has this form.
- **A value given twice to one instance by two elements of a keyed container is now
  refused.** The load fails with `errc::malformed_source` naming both places, at any depth
  and also where the two values are equal. 0.4.2 loaded the value that stands last. This
  turns a previously clean load into a failure. Keep one of the two values. See [Keying
  model](docs/api-using.md#keying).
  - Two anonymous instances,
    `<server><port>1</port></server><server><port>2</port></server>`, even if a named
    instance overrides the value. If they share no value they load as before.
  - A named instance and an undeclared element beneath an anonymous one, which is read as
    a key:
    `<server name="a"><port>1</port></server><server><a><port>2</port></a></server>`, in
    either order and whatever is selected. The key counts as a value, so
    `<server name="a"/><server><a><name>b</name></a></server>` is refused too.
- **An empty repeated instance is now refused.** `<node/>` on a repeated container, also
  with white space or comments in it, fails the load with `errc::malformed_source` naming
  its ordinal and its place, whatever is selected. 0.4.2 loaded
  `<node/><node><port>1</port></node>` as `cluster/node[1]/port=1`, with a gap, and inside
  a named instance `<route/><route><port>1</port></route>` as
  `cluster/server/route[0]/port=1`, without one. This turns a previously clean load into a
  failure. Remove the element or give it content. `<node port=""/>` loads, and so does
  `<node><tls/></node>` if `node` requires no field; it skips an instance of an earlier
  source, as `<node/>` did. A repeated leaf `<tag/>` still loads as the empty string. See
  [`xml_source`](docs/api-implementations.md#xml_source).
- **An undeclared attribute on the root of a document in a named space is now refused.**
  Under `with_space_name("engine")`, `<engine zzz="x">` fails the load with
  `errc::schema_violation`, like an undeclared attribute of any other element. This
  includes `xmlns`, `xmlns:xsi` and `xsi:schemaLocation`, which have no special meaning to
  the reader. 0.4.2 dropped the attribute without an error. This turns a previously clean
  load into a failure. Remove the attribute, or declare it. `inherit` on the root is
  grammar as before.
- **A declared attribute on the root of a document in a named space now gives its value.**
  `<engine host="h"><port>1</port></engine>` loads `host=h` and `port=1`, where 0.4.2
  loaded `port=1` alone &mdash; a silent value change. Without a schema every attribute of
  the root loads this way. A primary key written there is judged as it is when written as
  a child, so one that cannot name an instance, such as the name of a declared field, is
  refused with `errc::schema_violation`, which turns a previously clean load into a
  failure. Remove an attribute whose value was not meant to take effect.
- **A later document whose root is the same keyed instance no longer changes that instance
  under the default scope policy.** Without a space name, a root that is the container
  with the primary key and gives its key is now read as that instance, as it was inside
  another root such as `<cluster>`. Of `<server name="a"><port>1</port></server>` and a
  later `<server name="a"><port>2</port></server>` the stack loads `port=1`, where 0.4.2
  loaded `port=2` &mdash; a silent value change; a `host` that only the later document
  gives is left out as well. To keep the later values, leave the key out of the later
  document, load with `container_open_until_next_strain`, or make the documents an
  inheritance chain in which the derived root says `extend="wide"`. See [A keyed instance
  as the root](docs/api-implementations.md#keyed_root).
  - A flat source that names the instance in its paths is a layer of it too. Below the
    document, `server/a/host=h` takes the instance, so the `port` of the document is left
    out; above it, `server/a/port=2` is left out. 0.4.2 loaded both values in the first
    case and `port=2` in the second &mdash; a silent value change. Write `server/host` and
    `server/port`, which load as before.
  - Documents for two instances, `<server name="a">` and `<server name="b">`, and a flat
    `server/b/host=h` beside the root `a`, fail the load with `errc::invalid_selection`
    unless one is selected. 0.4.2 mixed both into one server. This turns a previously
    clean load into a failure. Select an instance.
  - In a chain, a derived root `<server name="a">` over a base of the same key, and
    `server/name=b` beside the root `a`, fail with `errc::layering_violation`; 0.4.2
    loaded both. Add `extend="wide"` to keep the values of the derived document, or
    `extend="narrow"` to keep those of the base, and leave the `name=b` out.
  - A root whose key cannot name an instance, such as `name=""`, `name="a/b"` or the name
    of a declared field, fails with `errc::schema_violation`, where 0.4.2 loaded it.
    Rename the instance.
  - A selection now finds such a root, and `extend` is valid on it. 0.4.2 refused both.
- **A primary key on the root element that holds a `[` outside the form of an ordinal is
  now refused.** `<server name="a[">`, `a[b` and `[0]` as the root element, where `server`
  holds the primary key, fail the load with `errc::malformed_source` for a malformed key
  path. 0.4.2 loaded them there; beneath another element it refused them already. This
  turns a previously clean load into a failure. Rename the instance. A flat source still
  loads such a name, and `xml::render_document` still writes it, in a document that the
  reader refuses.
- **The XML reader reports a name given twice, or an empty repeated instance, before the
  schema is asked.** Such a document returns `errc::malformed_source` also when the
  element concerned is undeclared. 0.4.2 refused an undeclared `<zzz/>` that stands twice
  in `<cluster>`, and `<server name="a"><name><x/></name></server>`, with
  `errc::schema_violation` &mdash; a changed error code. It loaded a misspelled field that
  two anonymous instances give, and `<server><prot><node/></prot></server>` with an
  undeclared `prot`. This turns a previously clean load into a failure. Correct the
  undeclared name as well, since the schema refuses it once the reader's fault is gone.
- **A key path longer than 4,096 characters is now refused.** The names from the root to
  the value count, with their separators, the ordinals and the text of primary keys, in
  characters and not in bytes. The load fails with `errc::malformed_source` naming the
  line and column of the element. 0.4.2 loaded paths of any length. This turns a
  previously clean load into a failure. Shorten the names or the key. See
  [`xml_source`](docs/api-implementations.md#xml_source).
- **`schema_projection` now says which elements repeat, and a pull without it refuses
  repeated siblings.** `set_repeated` and `is_repeated` are new and cover leaves and
  containers. `xml_source::pull()` called directly, without a projection, now returns
  `errc::malformed_source` for `<cluster><tag>a</tag><tag>b</tag></cluster>`, where 0.4.2
  returned two entries of one path. This turns a previously clean pull into a failure. A
  projection that you build by hand has to name its repeated leaves with `set_repeated`;
  `set_repeated_container` alone does not cover them. `load_config` hands over a complete
  projection, so a load needs no change. See [Optional
  affordances](docs/api-extending.md#affordances).
- **Errors about a malformed document give line and column in place of a byte offset.**
  Both count characters from 1 in the original text. The error codes are unchanged; code
  that reads the offset from the message has to change. A document without an element now
  says `document has no root element`, and a second root element, or a key value given to
  two instances, is named with both places. The other refusals by the reader now end with
  the place too: nesting beyond the depth cap, mixed content, a wrong root element, and a
  misplaced or wrong `inherit` or `extend`. A key that cannot name an instance is still
  reported without one.
- **A FIFO given as a document is now refused at once.** The load fails with
  `errc::unreadable_source`, as for a directory. 0.4.2 waited for something to open the
  FIFO for writing. This turns a hang into a failure.
- **A document path that Windows cannot convert is now an unreadable file.** A path in
  `load_options::document_paths`, or one that a document inherits, whose bytes are not
  valid in the active code page fails the load with `errc::unreadable_source` and quotes
  the path, where 0.4.2 let an exception out of `load_config`. A relative path, or one
  through a link, that leads to a name the code page does not hold fails in the same way.
  Give the path in the encoding of that code page. On other systems nothing changes.

### Flat emission (argv and env)

- **Argv output writes the ordinal of a list element, and of a keyed instance named by
  ordinal, in brackets.** `cluster/node[0]/tag[1]` renders as `--cluster-node-0-tag[1]=b`
  and, where `cluster/server` holds the primary key, `cluster/server[0]/host` as
  `--cluster-server[0]-host=h`; the ordinal of every other container stays plain &mdash;
  changed emitted text without a diagnostic. 0.4.2 wrote `--cluster-node-0-tag-1=b` and
  `--cluster-server-0-host=h`, which no replay loaded; the new ones replay. In a space
  that declares no path every ordinal has its bracket: `a[0]/b=1` renders as `--a[0]-b=1`,
  where the `--a-0-b=1` of 0.4.2 loaded as the key `a/0/b` without an error. If you store
  argv artifacts with such flags, render them again. A configuration built with
  `config::from_values` keeps the plain ordinal on its containers. See [Flat
  replay](docs/cli-grammar.md#flat-replay-and-repeated-anchors).
- **Every artifact now names the selected instance, also where no source wrote its key
  field.** With `a` selected, `cluster/server/a/port=80` renders `--cluster-server-name=a`
  in argv, `cluster/server/name=a` in the environment and `<server name="a">` in XML
  beside the port, where 0.4.2 rendered the port alone &mdash; changed emitted text
  without a diagnostic. The configuration loaded from the artifact holds
  `cluster/server/name`, which the original lacks. The XML document loads under the
  selection of `a`, which 0.4.2 refused, and with a `required` key field it can be written
  at all. Both turn a failure into a clean result. See [Flat
  replay](docs/cli-grammar.md#flat-replay-and-repeated-anchors).
  - All three renderers refuse a name with which the load of the artifact would fail, with
    `errc::malformed_source`, which turns a previously clean rendering into a failure: one
    that the field does not take, one that names no instance, such as the `x/y` of a
    reference, and one whose presence breaks a constraint group. Under at most one of
    `name` and `alias`, `cluster/server/a/alias=x` loads and is no longer rendered. 0.4.2
    left the key out. Rename the instance, or let the rule accept the key beside the
    content.
  - Flags beneath an anchor add the key too, and a value of the base that refers to the
    key with a fallback now finds it. Over `cluster/label=${rel:server/name ?? "none"}`
    and `cluster/server/a/host=h`, the flags beneath `cluster/server` change the label
    from `none` to `a` &mdash; a silent value change. Anchor the artifact at `cluster`, or
    nowhere: it then states the label.
  - An instance whose key field stands at the root of the keyspace is refused by
    `xml::render_document`, since no element can hold that key. Use the environment or
    argv artifact.
  - An instance whose name finds no value, as `cluster/server/${rel:label}/port=80`
    without a `label`, is still rendered without a key. If its key field is `required`,
    `xml::render_document_schema_blind` now refuses it, as `xml::render_document` does.
    Write the key field.
- **Argv output refuses a key with a segment of digits only.** `server/2/port` fails with
  `errc::malformed_source`, whether or not the configuration holds `server[2]/port`, which
  turns a previously clean rendering into a failure. 0.4.2 wrote `--server-2-port` for
  both keys. An artifact of `server/2/port` alone, which a space without elements loads,
  did replay. Give the element another name, such as `s2`, or use the environment
  artifact.
- **Argv output refuses a key whose flag does not split back into its segments.** The
  error is `errc::malformed_source` and names the key, the delimiter and the space name,
  which turns a previously clean rendering into a failure. Under the delimiter `--`, 0.4.2
  wrote `--a---b` for `a-/b` and for `a/-b`, and it reads as `a/-b`; with the space name
  `a-b` under `-` it wrote flags that read as flags of a space `a`. A template refuses
  such a space name too. Choose another delimiter or space name. `a/-b` still renders. See
  [Delimiter grammar](docs/cli-grammar.md#delimiter-grammar).
- **Argv output refuses an anchor that leaves an ordinal where no flag can hold it.** That
  is one above the last segment of the anchor, as `cluster/node/way` over
  `cluster/node[0]/way[1]/via`, and one of the container with the primary key, as
  `cluster/server` over `cluster/server[0]/host`. This is `errc::malformed_source`, which
  turns a previously clean rendering into a failure. 0.4.2 wrote `--0-1-via` and
  `--0-host`, and their replay was refused. In a space that declares no path, `a` over
  `a[0]/b` is refused as well; the `--0-b=1` of 0.4.2 came back as the key `a/0/b` without
  an error. Give the anchor the ordinal, `cluster/node[0]/way`, or place it further up.
  See [Flat replay](docs/cli-grammar.md#flat-replay-and-repeated-anchors).
- **An argv template beneath an anchor lists the elements that completion offers there as
  fields.** See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
  - Beneath an anchor with an ordinal, such as `cluster/node[0]`, `argv::render_template`
    lists the fields of the instance, where 0.4.2 gave an empty text &mdash; changed
    emitted text without a diagnostic. Give each repeated container that a flag still
    crosses its ordinal when you fill the template in.
  - Beneath an anchor that leaves out an ordinal above its last segment, such as
    `cluster/node/way`, the template is empty &mdash; changed emitted text without a
    diagnostic. 0.4.2 wrote `--via=`, which no source takes. Give the anchor the ordinal.
  - An ordinal on an element that has no instances, as in `cluster[0]`, and an anchor on a
    field behind an ordinal, `cluster/node[0]/port`, are refused with
    `errc::malformed_source`, where 0.4.2 gave an empty text. This turns a previously
    clean rendering into a failure. Drop the ordinal, or anchor at the container of the
    field.
- **No emitter writes a value that a load would expand.** A value that holds the opening
  of a token, `${`, complete or not, fails with `errc::malformed_source` naming the key,
  in argv, environment and XML output. This turns a previously clean rendering into a
  failure. `${rel:none ?? "${rel:host}"}` loads such a text, and `config::from_values`
  holds whatever it is given. 0.4.2 wrote it as it is, and the next load expanded it to
  another value without an error, or failed. The name of a selected instance is refused in
  the same way, where 0.4.2 left it out, and in the flat formats so is a key. To hand a
  token to a load on purpose, write that line or element yourself. See
  [Emitting](docs/api-using.md#emit).
- **`split_flag` is a new function in `nucleus/argv/cli_surface.h`.** It splits the body
  of a flag at the delimiter as `normalize_arg` does.

### XML emission

- **XML output without a space name is refused unless it has exactly one root element.** A
  document with several top-level keys or with none, and the template of such a space,
  return `errc::malformed_source`. 0.4.2 wrapped them in an element `config` that nothing
  declared, so `alpha/x` and `beta/y` came back as `config/alpha/x` and `config/beta/y`.
  This turns a previously clean rendering into a failure. Give the emitter a space name
  and read the document through `xml_source::with_space_name` with the same name; `config`
  keeps the root element that 0.4.2 wrote.
- **A document that is nothing but an empty container element is written back without a
  space name.** `<cluster/>` loads a configuration without a key, and the element names
  the root. 0.4.2 stored the empty string at `cluster`, and `render_document` refused the
  configuration with `errc::malformed_source`. This turns a failure into a clean
  rendering.
- **An XML document holds the empty container elements that the load saw.**
  `<auth><tls/></auth>` is written with its `tls` element, and an instance that holds
  nothing else keeps its place, as in `<node><tls/></node><node><port>1</port></node>`.
  0.4.2 stored the element as the empty string, and `render_document` refused the
  configuration with `errc::malformed_source`. This turns a failure into a clean
  rendering. Rendered with another space, one that declares the element without children,
  the document is refused, where 0.4.2 wrote it, which turns a previously clean rendering
  into a failure. Render with the space that loaded the configuration. See
  [Emitting](docs/api-using.md#emit).
- **XML output that its own reader would refuse or misread is refused in more cases.**
  Each of these returns `errc::malformed_source` naming the key, which turns a previously
  clean rendering into a failure. The first four concern `render_document_schema_blind`,
  the last two every document and template:
  - A value with a field beneath it, such as `a` beside `a/b`. Its reader refused the
    document, or lost the key without an error where the value was empty. Give the value a
    name of its own.
  - A name with and without an ordinal, such as `node/host` beside `node[0]/port`. Give
    every instance its ordinal.
  - An instance of the container with the primary key that is named by ordinal,
    `cluster/server[0]/host`, in a loaded configuration. It came back as
    `cluster/server/host`, and of two the last value without an error. Name the instances
    by their key and select one, or use the environment or argv artifact.
  - Any ordinal in a configuration loaded in a space that declares no path, such as
    `a[0]/b`. It came back as `a/b`, and of several the last value without an error. Use
    the environment or argv artifact, or declare the element with `repeated_element`.
  - Elements nested deeper than the 64 levels that the reader takes. Declare a flatter
    structure.
  - A key path longer than the 4,096 characters that the reader takes since this release.
    Shorten the names or the key.

  Not every case is covered: for a primary key such as `[0]` or `a[b`, which a flat source
  can load, `xml::render_document` still writes a document that the reader refuses. Use
  the environment artifact, or rename the instance. See
  [Emitting](docs/api-using.md#emit).
- **An XML template lists its elements in the order of their paths.** 0.4.2 listed them in
  the order of registration &mdash; changed emitted text without a diagnostic. Order means
  nothing to the reader; compare templates by their elements and not by their text.
- **XML documents hold the paths declared with `register_schema`.** With
  `register_schema("cluster/node/port")`, 0.4.2 refused a configuration that holds
  `cluster/node[0]/port` with `errc::malformed_source`,
  `unknown schema path 'cluster/node/port'`. The path, and every element that leads to it,
  is now written and read back. This turns a failure into a clean rendering.
- **An XML template lists the paths declared with `register_schema`.** 0.4.2 left them out
  &mdash; changed emitted text without a diagnostic. A declared path with a segment that
  is no XML name now refuses the template with `errc::malformed_source`, as an element
  does, which turns a previously clean rendering into a failure. Rename the segment.
- **A carriage return in a value is written to XML as `&#13;`.** 0.4.2 refused the value
  with `errc::malformed_source`, though its own reader took the reference. The value
  reloads unchanged. This turns a failure into a clean rendering. Env and argv output
  still refuse it, because it would end the line.
- **A primary key named `inherit` or `extend` is written to XML as a child element**
  &mdash; changed emitted text without a diagnostic. 0.4.2 wrote an attribute, which its
  own reader took as inheritance grammar: it refused the document, unless the key was a
  valid value of `extend`, or lost the key without an error where `inherit` stood on the
  root. Every other primary key stays an attribute.
- **XML output refuses a primary key that is empty, holds a `/`, is shaped like `x[0]` or
  equals a declared child of its container.** With a schema it returns
  `errc::malformed_source` with the reason that a load gives. No configuration loaded
  under that schema holds such a key; `config::from_values` can. 0.4.2 wrote it, and the
  reader of this release refuses each such document. This turns a previously clean
  rendering into a failure. Rename the instance. A key such as `[0]` or `a[b` is not
  covered: `xml::render_document` still writes it, and the reader refuses the document.
- **`schema_query_context` answers three more questions about the schema.** For a format
  module of your own, `declared_paths()` lists every declared path with the paths that
  lead to one, `key_fault()` says why a text cannot name an instance, and
  `merge_identifier_of()` gives the declared path of the identifier by which a repeated
  element merges. `schema_projection` has `declared_paths()` too.

### Shell completion

- **`generate_completion` now refuses a space name that no flag can lead with.** That is a
  name of several segments, such as `a/b`, and one that does not end at the first
  delimiter of its flags, such as `a-b` under `-` or `a-` under `--`. It returns
  `errc::malformed_source`, which turns a previously clean generation into a failure. For
  both `a/b` and `a-b` 0.4.2 offered `--a-b-port`, which `multispace_argv_source` reads as
  a flag of a space `a`. Choose a name of one segment, such as `a_b`, or another
  delimiter. See [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers).
- **No flag is offered beneath an anchor that leaves out an ordinal above its last
  segment.** Beneath `cluster/node/way`, where `cluster/node` repeats, the bash and zsh
  scripts and the text of `generate_help` hold no flag &mdash; changed emitted text
  without a diagnostic. 0.4.2 offered `--via` and `--*-via` there, which no source takes.
  Give the anchor the ordinal, `cluster/node[0]/way`. A collection merged by key is the
  exception that [Ordinal segment
  rule](docs/cli-grammar.md#ordinal-segment-rule--repeated-containers) describes.
- **An anchor may name an instance of the container with the primary key by ordinal.**
  `generate_completion` with the anchor `cluster/server[0]` offers the flags that it
  offers for `cluster/server`; 0.4.2 refused it with `errc::malformed_source`. This turns
  a failure into a clean generation. An ordinal on any other element that is no repeated
  container is refused as before.

### Tokenizer

- **The bytes that token expansion produces in one load are now bounded.** A load whose
  substitutions produce more than 67108864 bytes (64 MiB) fails with
  `errc::unresolved_token` (`expansion byte budget (67108864) exceeded`). Each
  substitution counts its output every time it is spliced, in either token pass, so 1 MB
  passed through three references counts as 3 MB; literal text counts nothing. 0.4.2
  bounded only the number of substitutions. This turns a previously clean load into a
  failure. Raise the ceiling with `load_options::expansion_byte_budget`, where `0` selects
  the default. See [What happens to a resolver's
  output](docs/api-extending.md#what-happens-to-a-resolvers-output).
- **`load_options` has a new member between `expansion_budget` and `log`.** Positional
  initialization that reaches `log` no longer means the same and may not compile, and the
  binary layout changes. This is an API change: name the members, as in `{.log = &sink}`,
  and rebuild.
- **A nested token in an unquoted fallback arm is now refused.** An arm behind a `??` that
  holds a `${...}` anywhere fails the load with `errc::unresolved_token` naming the nested
  token, also when a part of the arm is quoted and when an earlier arm wins. Under 0.4.2
  `${abs:a/none ?? ${abs:a/b}}` loaded the text `${abs:a/b}` instead of a value, and
  `${abs:a/b ?? ${abs:c}}` the value of `a/b`. This turns a previously clean load into a
  failure. Quote the whole arm to keep the text, `?? "${abs:a/b}"`, or name the path in an
  arm of its own, `?? abs:a/b`. See [Tree references](docs/api-using.md#tree-references).
- **A nested token in an `abs:` or `rel:` path is now refused.** A path is read as
  written, so `${abs:a/${abs:a/sel}}` never looked up the path it seems to name. It now
  fails the load with `errc::unresolved_token` naming the nested token, in every arm.
  Under 0.4.2 such a reference counted as absent and fell through to the next arm in
  silence: `${abs:a/${abs:a/sel} ?? "x"}` loaded `x`. This turns a previously clean load
  into a failure. Write the path out in full.
- **An argument list of a tree tokenizer token is now refused whatever its names hold.**
  For a tree tokenizer `emit`, `${emit.f'('x=1)}` now fails the load with
  `errc::unresolved_token` (`takes no argument list`) before the resolver is called, as
  `${emit.f(x=1)}` already did. 0.4.2 called the resolver for the field `f'` with the
  arguments silently dropped, and the same in an arm `?? a(b.c(x=1)` with a tree tokenizer
  of the category `a(b`. This turns a previously clean load into a failure. Remove the
  argument list.
- **A dot inside quotes no longer marks a tree tokenizer in a fallback arm.**
  `${abs:a/none ?? 'a.b'(x)}` now yields the text `'a.b'(x)`, and `?? 'it.s' ok` yields
  `'it.s' ok`, quotes included. 0.4.2 failed both with `errc::unresolved_token`, so this
  turns a failure into a clean load. A dot outside quotes still marks one: see [Tree
  references](docs/api-using.md#tree-references).
- **The error for a `??` in a token that cannot carry one says where it is valid.**
  `${env.NAME ?? "x"}`, `${ abs:a ?? "x"}` and `${"x" ?? y}` still fail the load with
  `errc::unresolved_token`; the message is now `?? is valid only in a token that starts
  with abs:, rel: or a tree tokenizer category, not in '${env.NAME ?? "x"}'`. Only the
  message changes. A host that matches on the old text must change its pattern.
- **The error for a token that never closes names a quote only when that quote is the
  cause.** It names the open quote if the token would close with that quote read as plain
  text, as in `${abs:a/absent ?? it's}`. `${env.HOME is Bob's dir ${x}` now gets the plain
  `unterminated ${ in value`, where 0.4.2 named the apostrophe although the token lacks
  its `}` in any case. Only the message changes.

### Keyed-merge collections

- **An entry that names the selected instance now obeys the scope policy in a collection
  merged by key too.** With `route` merged by either keyed mode and `a` selected,
  `cluster/server/a/route[0]/id=x`, followed by a later source's
  `cluster/server/a/route[0]/id=y`, now loads route `x` alone under the default policy and
  `file_level`, where 0.4.2 loaded `x` and `y` &mdash; a silent value change. Nor does a
  later `x` replace the earlier one under `replace_by_key`, and a document that re-opens
  `a` with `extend="narrow"` changes no route. Under `merge_mode::unite` a second `x` that
  the policy keeps out no longer fails the load, which turns a failure into a clean load.
  To let the later routes in, load with
  `strain_scope_policy::container_open_until_next_strain`, declare `extend="wide"` in the
  document that re-opens the instance, or leave the instance out of the path in a flat
  source, `cluster/server/route[0]/id=y`.
- **What names no instance now reaches the keyed collections of the selected one by the
  merge key.** 0.4.2 matched it by position, whatever the identifiers &mdash; a silent
  value change. See [Interactions](docs/keyed-composition.md#interactions).
  - `<server name="a"><route id="a" port="80" method="get"/></server>` under a runtime
    source's `cluster/server/route[0]/id=a, cluster/server/route[0]/port=90` loads route
    `a` with port `90` and no method under `merge_mode::replace_by_key`, and a route with
    a new identifier is added under either keyed mode. 0.4.2 kept port `80` and the method
    and dropped the later route, apart from a field that `a` lacked. Give every field in
    the later source, override one on the command line,
    `--cluster-server-route-0-port=90`, or remove an entry that must not apply.
  - `<server><route id="x" port="80"/></server>` beside
    `<server name="a"><route id="y"/></server>` loads `x` with port `80` and `y` without a
    port, where 0.4.2 loaded `y` with port `80` alone. With one identifier on both sides,
    `replace_by_key` keeps the element of the named instance whole, so state every field
    there.
- **`merge_mode::unite` now refuses an identifier of the selected instance that content
  without a name repeats.** The load fails with `errc::layering_violation` naming the
  identifier and where it stands. 0.4.2 loaded one route, with the fields of both. This
  turns a previously clean load into a failure. State the element once, or merge by
  `merge_mode::replace_by_key`.
  - In one document: `<server><route id="x" port="80"/></server>` beside
    `<server name="a"><route id="x"/></server>`.
  - In two sources: `cluster/server/a/route[0]/id=x`, followed by a later source's
    `cluster/server/route[0]/id=x, cluster/server/route[0]/port=90`.
- **A flat layer that gives one field of a keyed element both with and without the name of
  the instance is now refused.**
  `cluster/server/a/route[0]/id=x, cluster/server/a/route[0]/port=1` with
  `cluster/server/route[0]/id=x, cluster/server/route[0]/port=2` in one runtime,
  environment or argv layer fails the load with `errc::layering_violation`, where 0.4.2
  loaded port `1`. So do the plain entries `cluster/server/a/route/id=x` and
  `cluster/server/route/id=y`, which name one element twice, and one identifier at two
  ordinals, once in each form. This turns a previously clean load into a failure. Give
  each field in one form, and a further element an ordinal of its own.

  Under `merge_mode::replace_by_key` the refusal falls away when a higher layer replaces
  the element: below `cluster/server/route[0]/id=x` the first input loads route `x`
  without a port, where 0.4.2 kept port `1` &mdash; a silent value change. See [Flat
  sources](docs/keyed-composition.md#flat-sources).
- **The two forms of one flat layer now make one keyed element.**
  `cluster/server/a/route[0]/id=x, cluster/server/a/route[0]/port=1` with
  `cluster/server/route[0]/method=get` in one layer loads one route with all three fields,
  and the identifier may stand in either form. Under 0.4.2 the load failed with
  `errc::schema_violation` for an element without an identifier; this turns a failure into
  a clean load.
- **A repeated container that the selected instance fills only through a keyed collection
  now closes up.** `cluster/server/a/node[3]/output[0]/name=x` alone loads
  `cluster/server/node[0]/output[0]/name`, as a node with a plain field already did. Under
  0.4.2 it stayed at `node[3]` &mdash; a silent value change. Read the instances in their
  order, not by the ordinal a source wrote. See [Primary-keyed
  containers](docs/keyed-composition.md#primary-keyed-containers-without-a-merge-mode).
- **A keyed merge mode that cannot work is now refused when the space is built.**
  `config_space_builder::build()` returns `errc::rejected_registration` naming the
  element, and leaves the builder usable, where 0.4.2 built the space. This turns a
  previously clean build into a failure. See [The merge
  key](docs/keyed-composition.md#the-merge-key).
  - `merge_mode::unite` or `merge_mode::replace_by_key` without an identity group that
    provides the merge key. Every load failed with `errc::schema_violation` under 0.4.2,
    so the error moves to `build()`. Register the identity group.
  - Either mode on an element that does not repeat. 0.4.2 ignored the mode. Mark the
    element repeated, or drop the mode.
  - Either mode on a repeated element inside a collection merged by key. The merge of the
    enclosing collection decides the inner one, and the mode had no effect. Leave the
    inner element on `replace_by_ordinal`.
- **Flat entries of a collection merged by key are grouped by the identifier.** It opens
  each instance, and the fields after it belong to that instance until the next one, so an
  instance may leave a field out:
  `endpoints/output/name=a, addr=1, name=b, addr=2, port=3` loads, where 0.4.2 refused it
  with `errc::layering_violation` as not instance-major. This turns a failure into a clean
  load. Two inputs are refused with `errc::layering_violation` naming the field, which
  turns a previously clean load into a failure. Give each instance's identifier before its
  fields. See [Flat sources](docs/keyed-composition.md#flat-sources).
  - A field before the first of several identifiers, `addr=1, name=a, name=b`. 0.4.2 gave
    it to the first instance if that then had every declared field. Before a single
    identifier a field loads as before.
  - A field given twice within one instance, `name=a, addr=1, port=2, addr=3, name=b`.
    0.4.2 took the second `addr` for the start of the next instance and gave `b` the
    address `3`. A list of every name and then every address is refused as before, with
    another text.
- **Explicit ordinals and plain entries for one collection in one layer are now refused.**
  `endpoints/output[0]/name=a, endpoints/output[0]/addr=1, endpoints/output/name=b`, and
  the same forms in the other order, fail with `errc::layering_violation` quoting both
  entries. 0.4.2 silently joined the plain entry to the instance at ordinal 0, giving one
  output with one of the two names and `addr=1`. This turns a previously clean load into a
  failure. Use one form per layer; different layers may use different forms. An argv
  override such as `--endpoints-output-0-addr` patches the merged instance as before. See
  [Flat sources](docs/keyed-composition.md#flat-sources).
- **A repeated leaf inside an instance of a collection merged by key keeps every value,
  stored with its ordinals.** An output `a` with `<tag>x</tag><tag>y</tag>` loads
  `endpoints/output[0]/tag[0]=x` and `endpoints/output[0]/tag[1]=y`, the keys it has
  without a merge mode. 0.4.2 stored the leaf without ordinals, `endpoints/output[0]/tag`,
  and kept only the last value of each instance &mdash; a silent value change: both the
  keys and the values differ. Read the leaf with `get_all`, or address `tag[n]`.
- **Flat and argv layers may repeat a leaf of a keyed instance.**
  `endpoints/output/name=a, endpoints/output/tag=x, endpoints/output/tag=y` in a runtime
  layer, and the same as flags on the command line, load one output with both tags at
  `tag[0]` and `tag[1]`. Emitting such a configuration as XML now succeeds as well. 0.4.2
  refused the flat and argv inputs, and its XML emitter refused the leaf stored without
  ordinals, so this turns a failure into a clean load and a clean rendering. A field that
  does not repeat, given twice in one instance, is still refused.
- **A path below a keyed instance must name an instance of every repeated element on it.**
  `endpoints/output[0]/hop/host=h` (a repeated `hop` inside the output) and
  `cluster/node/output[0]/name=a` (a repeated `node` enclosing the collection) now fail
  with `errc::malformed_source` naming the repeated element, as they do without a merge
  mode. 0.4.2 loaded each at the path without an ordinal. This turns a previously clean
  load into a failure. Give the ordinal: `hop[0]`, `node[0]`.
- **A layer that writes a plain field of an instance now replaces the keyed collections in
  it.** A base `node[0]` with `label=L` and the outputs `a` and `b`, under a layer giving
  `label=N` and the output `x`, loads `label=N` with `x` alone. 0.4.2 kept the lower
  outputs beside the upper ones &mdash; a silent value change. To keep them, write only
  into the collection, `cluster/node[0]/output[0]/name=x`, or give them in the higher
  layer too. See [Interactions](docs/keyed-composition.md#interactions).
  - The same holds inside the selected instance: `cluster/server/node[0]/label=N` over
    `cluster/server/a/node[0]` with two outputs loads the label alone. It holds under
    every scope policy, and between two documents of a chain.
  - Inputs that the replaced instance conflicted with now load, which turns a failure into
    a clean load. Under `merge_mode::unite`, `label=N` with output `a` over a base output
    `a` loads the upper one, where 0.4.2 returned `errc::layering_violation`, and a
    `unique` value of an output that went is no longer compared, where it returned
    `errc::schema_violation`.

### Exception specifications

- **Only move operations, `swap` and destructors are still `noexcept`.** Every other
  public function, accessor and constructor dropped the specifier: among them the
  `config_space` and `config_space_builder` counts and `space_name()`, `config::root()`,
  `size()`, `empty()` and `degradations()`, the `config_node` queries, the `key_path`
  accessors, every `to_string`, `make_error_code`, `errc_category()`, `version()` and the
  observers of `nucleus::expected`. Since C++17 the specifier is part of the function
  type, so this is an API change: `noexcept(f())` now yields `false` for these, and
  binding one to a `noexcept` function pointer no longer compiles. Nothing else changes;
  no function throws where it did not before.
- **An owner token no longer requires a `noexcept`-comparable payload.** The requirement
  0.4.2 introduced is lifted: a payload whose `operator==` may throw is accepted, and an
  exception it throws propagates out of the token comparison. Existing code is unaffected.

### Diagnostics

- **Text that a message quotes can no longer add a line to it.** Every value, path, key,
  token, flag, identifier, selection, space name, group name and layer name from a source,
  a path or the host shows control characters, DEL, C1 controls and bidirectional controls
  as escapes such as `\n`, `\x1b` or `\xe2\x80\xae`. Everything else is shown as it is.
  This holds for every error, for the reports of `conflict_report::describe()` and the
  capability gate, and for the warnings that are logged, so a host can print any message
  of nucleus as it is. 0.4.2 wrote most of these texts raw: the value `x\n  - forged` of
  an enum field looked like a second reason in a `schema validation failed:` report. A
  host that matches on message text must re-check its patterns &mdash; a change of message
  text. See [`load_config()`](docs/api-using.md#load).
- **Text that host code returns into a message is shown whole on one line.** This concerns
  the reason of a converter, the verdict of a `validate_group`, the message of the
  `resolve_error` that a tokenizer or tree tokenizer returns, the string by which
  `inherit_policy::admissibility` rejects a parent, the reason of a `registration_policy`
  and the error of a source. Each is escaped in the same way: where a converter gives a
  reason of three lines, `first`, `second` and `third`, the message now reads
  `conversion failed for 'port': first\nsecond\nthird (layer: stack[0])`, with `\n`
  written out as two characters. Under 0.4.2 it had the three lines. A host that returns
  several lines, or that matches on message text, must re-check its patterns &mdash; a
  change of message text.
- **Refusals quote UTF-8 text and backslashes as they are.** Every message now has one
  form: control characters, DEL, C1 controls and bidirectional controls are escapes, and
  nothing else is. This changes the messages that already escaped the text they quote:
  those that refuse a registration, a CLI delimiter or a completion request, the errors
  about tree tokens, their fallback arms and references, about a space name that
  `multispace_argv_source::for_space` does not know, about a document path that has no
  parser factory and about an empty `inherit` attribute, and the report on `name()` after
  `build()`. A second element named `café` is refused with
  `schema element 'café' re-declares already-declared path 'café'`, where 0.4.2 wrote
  `caf\xc3\xa9` twice, and a backslash is no longer doubled. An escape in a message can
  therefore also be literal text: a line break and the two characters `\n` read the same.
  This reverses a part of the 0.4.2 entry on escaped host text. `nucleus::escaped_text` is
  unchanged, but it is no longer the form that messages use. A host that matches on
  message text must re-check its patterns &mdash; a change of message text.

### Building and consuming nucleus

- **`NUCLEUS_WERROR` now defaults off on a compiler newer than the newest one nucleus's CI
  builds with.** The vetted majors are GNU 14, Clang 23 and AppleClang 21. On a compiler
  whose major is above its entry, a top-level configure prints a status line saying so,
  and warnings stay visible but no longer fail that build; `-DNUCLEUS_WERROR=ON` makes
  them fatal again. A compiler with no entry, such as MSVC, keeps the previous default. A
  consumer through `add_subdirectory` or `FetchContent` is unaffected: it still gets no
  `-Werror` unless it asks. An existing build tree keeps the value it cached. This changes
  what building nucleus does: a top-level build that failed on such a compiler's new
  warning now completes.
- **Clang 23 now builds nucleus with `-Werror`.** The lifetime-safety suggestion,
  invalidation and experimental groups are switched off wherever the compiler has them,
  and every other lifetime-safety diagnostic stays an error. A top-level build that failed
  under Clang 23 now succeeds.
- **A null-dereference warning is now an error on GCC too.** The exemption that kept
  `-Wnull-dereference` out of `-Werror` is gone, so a top-level build with GCC 14 or older
  that only printed this warning now fails; `-DNUCLEUS_WERROR=OFF` keeps every warning
  non-fatal. A consumer through `add_subdirectory` or `FetchContent` is unaffected.
- **`NUCLEUS_BUILD_FUZZERS` builds libFuzzer targets for key paths, for token expansion
  and, with the XML module, for XML documents.** The option is off by default, needs
  `NUCLEUS_BUILD_TESTS=ON` and upstream Clang on Linux, and turns on AddressSanitizer and
  UBSan for the whole tree. Any other compiler or system, a build without tests, or
  `NUCLEUS_BUILD_SANITIZER` beside it, stops the configure with the reason.
  `scripts/run_fuzz_target.sh` runs one target with fixed limits on time, memory and input
  size.

## 0.4.2

This release makes the emitters honest. Where a previous version would render
something other than what was resolved &mdash; an ambiguous record, an invalid XML
name, a collapsed instance ordinal &mdash; the emitter now reports before producing
any output. Most entries from Instance ordinals through Delivery turn a previously
clean emit, or the load before it, into a failure; the rest change the emitted text,
the API or an error code, and each says which.

It reaches well beyond emission. Registration refuses more than it did: names,
schema paths and allowed values carrying a control character or shell syntax, empty
host callables, and malformed identity groups. Several APIs moved from throwing, or
from returning a bare value, to the value channel, so code that used their results
directly no longer compiles; the builder seal among them reverses a 0.4.1 entry, as
does the tokenizer's single substitution budget. A number of loads that succeeded
before now fail. Some collection and read fixes, and the new reading of the
fallback arms behind a `??`, instead change resolved values *silently* &mdash; no
diagnostic is emitted &mdash; and each is called out as such: re-verify the output
of any configuration that has repeated or keyed containers or uses `??`.
Generated bash completion now requires bash 5.0, and what nucleus requires to build
and what an installed package hands a consumer both changed. Read every group that
matches what you use. What the release adds without changing an existing interface
is listed last, under Additions.

### Instance ordinals

- **An instance ordinal above 4294967295 is now rejected.** The bracket grammar
  previously accepted up to 18 digits, but the engine represented an ordinal in
  `std::size_t`, so on a 32-bit build every ordinal past `UINT32_MAX` saturated to
  the same value: two distinct instances compared equal, matched the same anchor,
  and rendered identically. The accepted domain is now 1 to 10 decimal digits with
  a value no greater than 4294967295 &mdash; what every supported platform holds
  losslessly &mdash; and anything larger fails as a malformed key path naming the
  source and the path.
- **`key_path::ordinal_of` now returns `std::uint64_t`.** It returned `std::size_t`,
  and `ordinal_sort_key` pairs carry `std::uint64_t` the same way. Assigning the
  result to a `std::size_t` narrows only where `std::size_t` is
  narrower than 64 bits, as on a 32-bit build; code that deduced the type with
  `auto` now holds `std::uint64_t` on every platform.

### Flat emission (argv and env)

- **A key containing `=`, a carriage return, or a line feed is now rejected.** Such
  a key had no unambiguous flat spelling: `bad=key` rendered as the record
  `bad=key=value`, which reads back as the key `bad` with the value `key=value`. It
  is now refused both when the configuration is constructed from a raw map and when
  an emitter is asked to render it, in each case naming the offending key. Values
  are unaffected &mdash; `=` remains ordinary data to the right of the split.
- **An argv space name or CLI delimiter carrying those bytes is now rejected.** The
  space name is concatenated into the flag prefix and was not checked; a delimiter
  carrying a newline broke the record the same way a key did.
- **Flat template rendering now validates.** Template output previously ran no
  preflight at all &mdash; not even the line-break check the document path already
  performed &mdash; so a template could emit a record no reader could parse back.
- **A repeated instance now renders with its ordinal.** A document carrying
  `cluster/node[0]/port` renders as `--cluster-node-0-port=80` under argv and as
  `cluster/node[0]/port=80` under env. 0.4.1 stripped every ordinal and wrote
  `--cluster-node-port=80` once per value, leaving the read order to rebuild the
  instances. The text of every emitted document with a repeated container changes;
  `argv_source` and the env source read the new form back to the same instances.
- **An emit anchor is now matched against concrete instances.** Anchoring at a
  repeated container renders each instance led by its ordinal (`--0-port=80`), and
  anchoring at one instance (`cluster/node[1]`) renders that instance alone. 0.4.1
  compared the anchor as a plain text prefix and silently skipped every key beneath
  a repeated anchor. An anchor that names a scalar key, which 0.4.1 also skipped, is
  now refused with `errc::malformed_source`.
- **argv rendering refuses a key segment that carries the delimiter.** Under the
  default `-` delimiter, a key such as `app/log-level` is refused with
  `errc::malformed_source` in both the template and the document, because
  `--app-log-level` reads back as `app/log/level`. 0.4.1 wrote it. A schema with a
  hyphenated element name needs a different delimiter to be emitted as argv.

### XML emission

- **Element names and text are validated against XML 1.0 before anything is
  emitted.** Malformed UTF-8, a name that is not a valid `NameStartChar`/`NameChar`
  sequence, and code points outside `Char` (including U+FFFE and U+FFFF) previously
  produced a success result and an unparseable document. They now report.
- **XML template rendering now validates at all.** Template emission previously
  checked nothing, including the wrapper element, despite the document path
  validating it. A schema element whose name carries bracket-index notation is now
  refused at registration rather than emitted as the invalid name `<node[0] />`.
- **The XML document emitter now takes the sealed space, and its old overloads are
  gone.** `xml::emit_document(config, out, space_name)` and the overload taking a
  `schema_projection` are removed. `xml::emit_document(config, space, out,
  space_name)` is the ordinary, schema-aware form, and
  `xml::emit_document_schema_blind(config, out, space_name)` is the explicit
  config-only one. `xml::emitter` is now a class constructed from the space name,
  with no public `space_name` or `proj` member, and its `emit_document` takes the
  space as well. `xml_emitter.h` no longer includes `config.h`, `config_space.h` or
  `schema/projection.h`. Each of these is a compile error, not a behavior change.
- **The schema-aware XML document form refuses a configuration the space does not
  describe.** Before any output it reports, with `errc::malformed_source`, a path
  the schema does not declare, an ordinal on a path that is not repeated, a
  repeated path without one, a value on a structural path, and a required primary
  key that is absent from an instance. Primary keys render as attributes on their
  container without a projection being passed in.

### Delivery

- **`unwritable_destination` is documented as the delivery failure it is.** An
  emitter renders and validates a complete document in owned storage before
  delivering it; a failure to accept those bytes is reported as
  `unwritable_destination`, distinct from the renderer's `malformed_source`. An
  emitter never flushes: success means the stream buffer accepted every byte, and a
  later flush, close or persistence failure is the caller's and lies outside the
  emitter result. A short write's accepted prefix is not rolled back.
- **The `config_emitter` concept now requires the owned rendering pair.** It
  requires `render_template(space)` and `render_document(config, space)`, each
  returning `expected<std::string, error>`, where it required
  `emit_template(space, out)` and `emit_document(config, out)`. A host emitter
  written against the 0.4.1 concept no longer satisfies it. The shipped emitters
  keep their stream-writing `emit_*` functions beside the new `render_*` ones.
- **Every `errc` value from `invalid_inheritance` on moved up by one.**
  `unwritable_destination` was inserted after `malformed_source`, and the
  enumeration carries no explicit values, so `static_cast<int>` of those codes, and
  `std::error_code::value()` for them, differ from 0.4.1. Nothing reports the
  change: a code stored, logged or compared as a number under 0.4.1 now names a
  different failure. Compare enumerators, never their integer values.

### Shell completion

- **The generated bash completion now requires bash 5.0.** On bash 3.2, the macOS
  `/bin/bash`, and on any 4.x, including the 4.4 of RHEL 8 and its rebuilds, the
  script still sources cleanly but registers nothing, and says nothing: the source
  exits 0 and `complete -p` is simply empty. A bash script loaded into zsh through
  `bashcompinit` registers nothing either, since zsh has no `BASH_VERSINFO`; load
  the zsh script there.
- **The script's last line now guards the registration.** It reads
  `if [ "${BASH_VERSINFO[0]}" -ge 5 ]; then complete -F _<prog>_complete <prog>; fi`
  where it used to be a bare `complete -F` line. A host that rewrote that line
  &mdash; to append aliases, or to strip it and register further names &mdash;
  must adjust to the new shape.
- **The zsh script's function, and the file it installs as, are now named
  `_nucleus_<ident>`.** `<ident>` is `prog` with every byte other than a letter, a
  digit or `_` replaced by `_`. Programs whose names differ only in such bytes,
  such as `my-tool` and `my.tool`, share an `<ident>`, and so share function names
  in zsh as in bash; they do not complete correctly side by side. 0.4.1 named the
  function `_<ident>`, so a program named after one of zsh's completion functions
  replaced that function for the whole shell, on zsh 5.0.8 through 5.9 and on
  either install route. With `tags`, every completion through `_arguments` stopped
  and printed a recursion error, or hung on Ubuntu 24.04's zsh 5.9; with `files`,
  file-name completion stopped; with `values`, a completion calling
  `_values` was offered the program's flags. No function of zsh's completion
  system carries the `_nucleus_` prefix. A script for a program with a repeated
  container also defines `_nucleus_<ident>-ordinal`, so sourcing it replaces any
  function of that name already defined; no program's completion function can
  carry that name. Save the script on `$fpath` as `_nucleus_<ident>`, remove the
  `_<ident>` file an earlier release installed, and delete `compinit`'s dump
  (`${ZDOTDIR:-$HOME}/.zcompdump`, or the file passed to `compinit -d`) before
  starting a new shell. `compinit` registers the first `#compdef` file it finds
  for a program, scanning `$fpath` in order, so a leftover can be the one
  registered, and the program then keeps the earlier release's completion, with
  no message. A dump written while the leftover was installed still names it,
  and the program's completion then fails with `function definition file not
  found`. The new script saved under the old name instead completes nothing
  on its first TAB, and completion starts on the second. The emitted text and the
  install name change with no diagnostic.
- **The zsh script's last line now registers the completion when the script is
  sourced.** It reads
  `if [ "$funcstack[1]" = "_nucleus_<ident>" ] && [ "${zsh_eval_context[-1]}" != file ]; then _nucleus_<ident> "$@"; else compdef _nucleus_<ident> <prog>; fi`
  where it used to be a bare `_<ident> "$@"`. Sourcing the 0.4.1 script after
  `compinit` printed
  `_arguments:comparguments:327: can only be called from completion function` and
  registered nothing. Sourced after `compinit`, the script now registers silently
  whatever the file is named, and whether `source` is given its bare name, a `./`
  path or an absolute path, or finds it through `$path`. A file autoloaded from
  `$fpath` under its install name completes on the first TAB, as before. A host
  that rewrote that line must adjust to the new shape.
- **A program name that is not a bare command token is refused.**
  `config_space::generate_completion` now returns `expected<std::string, error>`
  rather than `std::string`, so a caller that used the result as a string no
  longer compiles. The name reaches shell command position unquoted, so a `prog`
  that opens with anything but a letter, a digit or `_`, or that carries anything
  but letters, digits, `.`, `_` and `-`, is refused with `errc::malformed_source`
  before any script text exists. Each segment of a non-empty `space_name` is held
  to the same grammar, since it lands in the script's word list beside every flag.
- **A completion anchor with an ordinal on a non-repeated segment is refused.**
  `generate_completion` reports it with `errc::malformed_source`. A concrete anchor
  on a repeated container, such as `cluster/node[1]`, now completes the flags
  beneath it.
- **`completion_option::has_ordinal_wildcard` is replaced by `ordinal_slots`.** A
  host that builds or reads a `completion_model` itself no longer compiles. The new
  member holds the byte offset of each `*` in the flag that stands for an instance
  ordinal; a list that is not strictly ascending, or whose offsets do not land on a
  `*`, is ignored and the option completes as its literal flag. A flag crossing two
  repeated containers carries two slots, as in `--cluster-node-*-route-*-port`.
- **A typed word that opens a quote after other text is offered nothing.** The
  generated bash completion completes nothing for words such as `--mode=d'e<TAB>`
  and `--mode='d''e<TAB>`: readline keeps the text typed before the quote open at
  the cursor, so a reply would repeat that text in the argument. With a quote or a
  backslash right of the cursor in the same word, such a word is offered nothing
  wherever the cursor sits in it, even where no text would repeat; a quote or a
  backslash in a later argument does not matter. A word that opens with its quote,
  as in `--mode='d<TAB>`, still completes. Every script also defines the shell
  functions `_<prog>_quote` and `_<prog>_line` beside `_<prog>_complete`, so
  sourcing it replaces any function of either name already defined. What
  completion offers, and the emitted text, change with no diagnostic.
- **The generated zsh completion escapes what zsh would expand.** Every byte of a
  flag or an allowed value but letters, digits and `-_./+,@%` is now backslashed,
  `*` and `=` included: `_arguments` evaluates a value list under `extendedglob`
  and `nullglob`, where `*` generates file names and a leading `=` expands to a
  command's path. A `-` or `+` ending a flag that takes no value is escaped as
  well, since the spec grammar reads it as an argument marker. A description
  shows C0 controls and DEL in caret form, and C1 controls and the Unicode
  `Bidi_Control` set as `\xNN` escapes. 0.4.1 escaped only the bytes that end a
  description or separate a value list's members, and wrote each flag as given.
  What zsh offers, and the emitted text, change with no diagnostic.
- **A typed `\*` in a zsh flag now completes.** Under a `*` delimiter, zsh inserts
  each `*` of a flag as `\*`, and the generated completion compared that typed
  word with its backslashes, so a flag such as `--cluster\*node\*2\*` completed
  nothing. The typed word is now read with its quoting removed, so on zsh 5.9
  such a flag completes, as does one whose delimiter holds a space or another
  byte zsh escapes. What zsh completes, and the emitted text, change with no
  diagnostic.
- **Before zsh 5.9, the zsh script offers no flag holding a byte outside
  printable, non-syntax ASCII.** zsh before 5.9 inserted shell syntax unquoted, so
  a `*` in a flag was globbed, and shell syntax in a host delimiter, such as
  `$(...)` or `;`, ran when the completed command line ran. The script learns the
  version from zsh's `is-at-least`, and stays supported on zsh 5.0.8 and later.
  Before zsh 5.9, the wildcard flags of a repeated container and every flag
  holding a syntax character, a control byte or any non-ASCII byte are no longer
  offered, a flag such as `--größe` among them. zsh 5.9 judges a non-ASCII
  character by the C library, so it may insert it quoted on one platform and as
  typed on another. The emitted text of a script with an ordinal option or such a
  flag changes, with no diagnostic.
- **The text of the generated scripts changed throughout this release.** Beyond the
  last line, the bash and zsh scripts differ from 0.4.1's in many places. Treat
  them as opaque output to install as written; a host that post-processes either
  script must re-check its edits against the new text.

### Builder and lookup results

- **`config_space_builder::build()` now returns `expected<config_space, error>`.**
  A caller that used the result as a `config_space` no longer compiles. A second
  `build()` is reported as `errc::sealed_builder` and does not throw, and a
  `name()` on a spent builder no longer throws either: it still returns the
  builder, and the refused name is recorded as a report in `conflicts()`. This
  reverses 0.4.1's "A spent builder now throws" entry; both cases are now loud on
  the value channel instead.
- **`multispace_argv_source::for_space()` now returns
  `expected<space_view, error>`.** A name that was never registered is reported as
  `errc::malformed_source` naming the space, where 0.4.1 threw
  `std::invalid_argument`. A caller that used the result as a `space_view` no longer
  compiles.
- **A `config` is now built from a raw map through `config::from_values`.** The two
  public constructors taking a value map are private, so code that constructed a
  `config` directly no longer compiles. `config::from_values(values, origins)`
  returns `expected<config, error>`, refusing a key that does not parse or that
  carries `=`, a carriage return or a line feed with `errc::malformed_source`, and a
  leaf stored both plain and indexed with `errc::schema_violation`.

### Registration

- **An element name must be one clean path segment.** `register_element` now
  refuses, with `errc::rejected_registration`, an empty name and one carrying a
  separator, a space, a control character &mdash; C0, DEL, the C1 range and the
  Unicode `Bidi_Control` set &mdash; or any of ``!"#$%&'()*:;<>?[\]`{|}~``. A name
  reaches the completion word list, which the shell expands rather than merely
  splits, and every shell draws it exactly as typed. 0.4.1 refused only a name that
  opens with a digit, which is still refused; `=` is still admitted.
- **A schema path segment is held to the element-name rule.** `register_schema`
  refuses, with `errc::rejected_registration`, a path that does not parse and one
  whose segment opens with a digit or carries a separator, a space, a shell
  metacharacter or a control character. Nothing of a refused path is stored.
- **An allowed value carrying a control character is refused.** Any control
  character in an allowed value, a newline or a NUL included, is refused at
  registration with `errc::rejected_registration`, naming the element and the
  value. 0.4.1 accepted it, and the completion menus then dropped the value without
  a word. A host that builds a `completion_model` itself skips this rule, and an
  emitter renders such a value as given.
- **A child declared beneath a required element is refused.** The refusal names
  both elements. 0.4.1 accepted the declaration. A required leaf still attaches
  whether or not it repeats.
- **An empty host callable is refused when it is handed over.** Installing a
  tokenizer whose field or function resolver is empty, a tree tokenizer whose
  resolver is empty, or a converter that is empty is refused with
  `errc::rejected_registration`, naming what was empty. 0.4.1 accepted each and
  failed with `std::bad_function_call` the first time a load called it. A
  tokenizer's wildcard resolver may still be empty: that is how "no wildcard" is
  spelled.
- **An identity group may not reuse a namespace or list a member twice.**
  Registering a second identity group under a namespace name already held, or one
  naming the same member twice, is refused with `errc::rejected_registration`.
- **A CLI delimiter that opens with a digit or carries a control character is
  refused.** `cli_delimiter::parse` rejects `1x` as it already rejected `1`,
  narrowing 0.4.1's digit rule further, along with any C0 byte, DEL, C1 control or
  `Bidi_Control` code point. The parse reason quotes the delimiter escaped.

### Collections

These change resolved values *silently* &mdash; no diagnostic is emitted.

- **A layer now replaces only the repeated-container instances it addresses.** A
  two-instance layer over a three-instance base resolves to three instances: the
  first two from the higher layer, whole, and the third from the base. 0.4.1
  removed the third. Under nested repetition the unit replaced is the innermost
  instance the path names, and the rule holds inside a selected strain. A repeated
  leaf outside any repeated container is still replaced as one whole list.
- **Repeated leaves inside one instance each keep an ordinal of their own.** Two
  `<mark>` elements inside one `<node>` resolve to `mark[0]` and `mark[1]`. 0.4.1
  collapsed them onto one value, the last.
- **A layer keeps a nested instance it writes before a later field of the same
  instance.** Within one layer, an instance's fields survive whatever their order:
  a document writing `<route><port>300</port></route>` before `<label>` in one
  `<node>` resolves both `node[0]/route[0]/port` and `node[0]/label`, where 0.4.1
  kept only the label. The same holds for a runtime source's entries and inside a
  selected strain.
- **A selected strain renumbers its repeated instances without a gap.** Within the
  selected strain, the surviving instances of a repeated container are re-indexed
  to contiguous ordinals, and an instance that resolves no value leaves no gap, so
  an empty element renumbers the ones after it though nothing was removed. With
  `<server name="primary"><route/><route><port>9</port></route></server>` selected,
  `cluster/server/route[0]/port = 9` resolves, where 0.4.1 resolved `route[1]/port`.
  A repeated container outside a selected strain keeps the gap: `<node/><node>`
  with content in the second element still resolves it at `node[1]`.
- **Repeated and keyed elements directly under a named space's root are now
  instances.** Under an XML source given a space name, sibling repeated elements
  beneath the root resolve to distinct indexed paths, and sibling keyed elements
  carry their key and reach strain selection. 0.4.1 collapsed them onto one path,
  the last sibling winning. A duplicate primary-key value there now fails the pull
  with `errc::malformed_source`.
- **Re-opening the selected strain across inheritance no longer drops its
  values.** Under `extend="wide"`, the instances of the parent's collection that
  the derived document does not address now survive; 0.4.1 dropped them. Under
  `extend="narrow"`, content the active scope policy excludes no longer removes
  what it addressed: with `file_level` or the default policy, a narrow re-open
  supplying one route over a parent's two resolves to the parent's two routes,
  unchanged, and a keyed field it overrides keeps the parent's value; under
  `container_open_until_next_strain` its content still composes below the next
  competing strain's layer. 0.4.1 dropped the strain's primary-key value, and
  every value of the strain once the derived document supplied an instance. The
  same holds without `extend`: a keyed value a higher stack source supplies
  outside the policy's bounds, and under `file_level` a general value a derived
  document overrides, leave the lower layer's value in place. An `extend` strength
  now applies to the document that declares it: in a chain that re-opens a strain
  more than once, each document's content follows its own strength, where the
  highest document's strength used to decide for all of them, and a stack source's
  value in the selected strain no longer bypasses the scope policy, whether a
  document re-opens the strain wide or the stack source declares `extend="wide"`
  itself. A layer addressing one field of one instance in the selected strain also
  no longer drops fields of the instances it does not address.
- **A `replace_by_key` merge keeps each identifier at its first position.** An
  instance replaced by a higher layer stays at the ordinal where its identifier
  first appeared; 0.4.1 moved it after the lower layer's surviving instances.
- **A command-line flag given twice for one instance now takes the later value.**
  For a flag addressing an instance by ordinal, such as `--cluster-node-0-port`,
  0.4.1 kept the first occurrence on the command line. A flag addressing an
  instance nested inside another, such as `--c-n-0-r-0-p`, now loads; 0.4.1
  refused it as an undeclared path.

These can fail a load that succeeded before.

- **A key that names a repeated container without an instance fails the load.**
  With `node` declared repeated, a source supplying `cluster/node/port` now fails
  with `errc::malformed_source`, naming the source, the path and the container.
  0.4.1 stored it beside the instances, and only a typed leaf failed, at
  conversion.
- **A required element is checked in every instance.** A required element under a
  repeated container is reported missing, as `errc::schema_violation`, for each
  instance that lacks it, on that instance's own path. 0.4.1 was satisfied by any
  one populated sibling. A container resolving to no instances reports nothing.
- **A leaf stored both plain and indexed is refused.** A configuration carrying
  both `cluster/x/port` and `cluster/x[0]/port` fails the load with
  `errc::schema_violation`, naming both concrete paths.
- **A duplicate identifier within one layer of a `replace_by_key` merge is
  refused.** It fails the load with `errc::layering_violation`. 0.4.1 let the last
  instance in the layer win. The same identifier in different layers still
  composes.
- **A keyref resolves within its own instance and needs exactly one target.** A
  reference inside an instance of the namespace's repeated scope is matched only
  against that instance's identifiers; one outside every instance is matched
  against all of them. Zero or several candidates fail the load with
  `errc::schema_violation`, naming the qualified scope. 0.4.1 accepted a value
  found anywhere in the namespace. `follow_keyref` follows the same rule.
- **A stack source's `extend` no longer counts for the re-open rules.** For an
  `extend` on a named instance, a load now ends as it would if the stack source
  declared none. An `extend` on a repeated container still fails the load with
  `errc::layering_violation` from any source, a flat one included. A derived document
  that re-declares a named instance of its parent without `extend`, for example to
  override one of its routes, fails with `errc::layering_violation` as a duplicate
  even when a stack source declares `extend` for that instance. 0.4.1 accepted the
  stack source's `extend` in the document's place and loaded.
- **A stack source no longer hides a derived re-declaration from the re-open
  rules.** A derived document that re-declares a named instance of its parent
  without `extend` fails with `errc::layering_violation` as a duplicate even when
  a stack source overwrites every value it wrote, as it already did with no stack
  source. 0.4.1 loaded it.

These accept more than before.

- **`unique` and identity-group values pool within their enclosing instance.** Two
  `<node>` instances may each hold a route on the same port, and two node instances
  may reuse one identifier. Duplicates inside one enclosing instance are still
  refused. This narrows 0.4.1's "duplicates across instances are now rejected" to
  the instance that encloses the collection.
- **A repeated element beside a keyed container no longer fails the load.** A
  repeated element whose instances sit at the depth of a keyed container's
  instances, anywhere outside that container, now loads: a repeated `sink` leaf
  under a plain `cluster/logging`, or a repeated `member` nested in a repeated
  `cluster/pool`, each beside the primary-keyed `cluster/server`. 0.4.1 failed the
  load with `errc::schema_violation`, with or without a selection, reading the
  instance's ordinal as the keyed container's primary-key value.
- **A stack source's `extend` over an instance one document declares loads.** A
  stack source declaring `extend` for a named instance that only one document
  declares now loads as it would without the `extend`. 0.4.1 failed the load with
  `errc::layering_violation`, reporting that the instance has no base.
- **A narrow re-open a stack source overwrites loads.** An `extend="narrow"`
  re-open of a named instance, identity-only or not, whose every value a stack
  source overwrites now loads, its values following the scope policy. 0.4.1
  failed the load with `errc::layering_violation`, reporting that the instance
  has no base.

### Reading a resolved configuration

The first three change results *silently*.

- **`get_all` and `get_all_as` honor explicit ordinals and order by every one.** A
  partly indexed query such as `cluster/node[1]/route/port` gathers the routes of
  `node[1]` alone, where 0.4.1 returned nothing, and nested results are ordered by
  the whole ordinal tuple rather than by the first ordinal alone.
- **Selector depth now counts observable edges, and `under()` is relative.**
  `at_depth(n)` counts the synthetic repeated node and each instance as an edge, and
  `at_depth(0)` selects the roots themselves, so on a root anchor 0.4.1's
  `at_depth(n)` is now `at_depth(n + 1)`; `children()` is `at_depth(1)`.
  `under(subpath)` now resolves relative to the selector's current roots, where
  0.4.1 matched an absolute path prefix; an omitted ordinal fans out across every
  instance, and the subtree it reaches becomes the root set for later structural
  operations.
- **`config_node::visit` now stops the whole walk when the callback returns
  false.** 0.4.1 skipped only that node's descendants and carried on with its
  siblings.
- **Typed reads on repeated paths report different codes.** `get_as` on a partly
  indexed path that still crosses a repeated container reports
  `errc::index_required` naming the first container it leaves unindexed, where
  0.4.1 reported `errc::absent_key`. `get_all_as` on a repeated path holding only
  untyped values reports `errc::missing_converter`, also where 0.4.1 reported
  `errc::absent_key`.

### Tokenizer

- **One substitution budget now spans both token passes.**
  `load_options::reference_budget` is gone, so code that set it no longer
  compiles. `load_options::expansion_budget` now bounds every substitution in the
  load, across the fold and the reference stage, and `0` selects the engine
  default of 10000. This reverses 0.4.1's 2500 first-pass cap and its "a value of
  `0` selects the 2500 default": a host that raised `expansion_budget` for the
  first pass now sets the ceiling for the whole load.
- **A tree tokenizer's output is resolved before it is stored.** A token carried in
  a resolver's output is now expanded, where 0.4.1 stored the output verbatim
  &mdash; a silent value change. A token body naming no scheme and no registered
  category fails the load with `errc::unresolved_token`, so a resolver returning
  `PREFIX=${HOME}/bin` must quote it as `PREFIX=${"${HOME}"}/bin`. A resolver that
  re-emits its own token fails as a cycle, and one depth cap bounds the nesting
  across the whole expansion.
- **A `}` inside a quoted fallback arm of a tree reference stays literal.**
  `${abs:a/missing ?? "}"}` now yields `}`; 0.4.1 ended the token at that brace
  and yielded `""}`. Either quote works: `?? '}'` yields `}` as well. A quoted
  function argument already behaved this way.
- **A single-quoted fallback arm is a literal, the same as a double-quoted one.**
  `${abs:a/missing ?? 'x'}` now yields `x`, where 0.4.1 kept the quotes and
  yielded `'x'` &mdash; a silent value change. A `??` inside a quoted arm of either
  kind no longer splits it: `?? 'a??b'` yields `a??b`, where 0.4.1 yielded `'a`,
  again without a diagnostic. A single-quoted arm can carry a `"`, and a
  double-quoted one a `'`.
- **A quoted fallback arm is a literal even when it carries a dot.** The arm is
  read as a quoted literal before it is read as a reference, so `?? "1.5"` now
  yields `1.5`, where 0.4.1 read the dot as a category separator and failed the
  load with `errc::unresolved_token` (`unknown tree tokenizer category`). A
  resolver's output quoted the same way is a literal too: `${"${HOME}/.config"}`
  yields `${HOME}/.config`. Each turns a failing load into a clean one.
- **An arm is a quoted literal only when one quoted run spans all of it.**
  `?? "a" "b"` now yields `"a" "b"` from the unquoted floor, where 0.4.1 stripped
  the outer pair and yielded `a" "b` &mdash; a silent value change. A resolver
  returning `${"a" "b"}` fails the load with `errc::unresolved_token`
  (`unrecognized token body`) rather than yielding `a" "b`.
- **A nested token inside a function argument keeps its quotes.** The nested
  token is handed on unchanged and lexes its own arguments when it resolves.
  `${string.concat(values=[${string.concat(values=['a,b', 'c'])}, 'd'])}` now
  yields `a,bcd`, where 0.4.1 stripped the inner quotes and yielded `abcd`
  &mdash; a silent value change. A quoted space or `)` inside the nested token is
  kept the same way: `to=' y '` keeps its spaces, and `to=')'` no longer fails the
  load.
- **A tree-tokenizer field naming a nested path is refused before dispatch.** A
  field carrying `/` is reported as a missing field, so a `??` fallback still
  applies, and the host resolver is never called with it.
- **A `??` in a first-pass token is refused.** `${env.NAME ?? "x"}` now fails the
  load with `errc::unresolved_token` and the message `?? is the tree-reference
  (pass-2) fallback operator; pass-1 token '${env.NAME ?? "x"}' cannot use it`.
  0.4.1 looked up an environment variable literally named `NAME ?? "x"` and
  reported it as not set, so the fallback the text asks for never applied. That
  load failed in 0.4.1 as well, with the same code, so only the message changes.
  A host first-pass tokenizer `host` whose wildcard resolver answers any name was
  handed the name `NAME ?? "x"` in 0.4.1 and loaded, so for it
  `${host.NAME ?? "x"}` is a case where a clean load now fails. `??`
  stays the fallback of a tree reference such as `${abs:a ?? "x"}`, and a `??`
  inside a quoted run, a nested token or an argument list belongs to that text:
  `${string.upper(value=a??b)}` still yields `A??B`.
- **A tree-tokenizer token carrying an argument list is refused.** For a host tree
  tokenizer `emit`, `${emit.f(x=1)}`, alone or as a `??` arm, now fails the load
  with `errc::unresolved_token` (`takes no argument list`) before the resolver is
  called, where 0.4.1 called the resolver for `emit.f` with the arguments silently
  dropped. `${emit.f()}` is refused the same way. The refusal ends the chain, so
  `${emit.f(x=1) ?? "y"}` fails rather than yielding `y`. A `??` inside the
  argument list no longer splits the arm. `${abs:a/missing ?? emit.f(x=a??b)}` is
  refused whole where 0.4.1 split it and yielded `emit.f(x=a`, so a clean load now
  fails. `${abs:a/missing ?? (a??b)}` now yields `(a??b)` where 0.4.1 yielded
  `(a`, a silent value change. A `(` left unclosed holds the rest of the body,
  every later `??` included, in its arm: `${abs:a/missing ?? a(b ?? c}` now yields
  `a(b ?? c` where 0.4.1 yielded `a(b`, again without a diagnostic, and in the
  first arm of an `abs:` or `rel:` reference it takes the fallback with it, so
  `${abs:a(b ?? "x"}` now fails the load with `errc::unresolved_token`
  (`absent reference target`) where 0.4.1 yielded `x`. An unquoted
  arm holding a dot is read as a tree-tokenizer dispatch, and one with a `(` after
  the dot is now refused even when its list does not parse: `?? see.note(1)` no
  longer yields `see.note(1)` from the floor. Quote floor text that contains a dot,
  as in `?? "v1.2 (beta)"`.

### Inheritance and document loading

- **An empty `inherit` attribute is refused.** `inherit=""` fails the pull with
  `errc::malformed_source`. 0.4.1 read it as a relative parent path of `""`, joined
  it onto the declaring file's own directory, and handed that directory to the
  document factory as if it were a document.
- **Admissibility is decided before a candidate parent is read.** The policy's
  `admissibility` callback now runs once the factory has built the parent's handle
  and before the parent is pulled, so a refused parent is never parsed and its own
  ancestors are never opened. A refused parent that is also malformed now reports
  the refusal rather than its parse error. Any I/O the factory performs to build
  the handle has still happened.
- **Naming documents without a parser factory fails the load.** Non-empty
  `load_options::document_paths` with an empty `make_document` is reported as
  `errc::unreadable_source`. 0.4.1 skipped the whole inheritance expansion and
  loaded the rest of the source stack without the documents.

### Diagnostics

- **Host text quoted in a refusal or a diagnostic is now escaped.** Registration
  and completion refusals, tree-resolver diagnostics, the CLI delimiter's parse
  reason and the multispace lookup quote host-supplied names, paths and values
  through one escaper: every byte outside printable ASCII becomes `\xNN`, with
  `\n`, `\r` and `\t` for those three, and a backslash is doubled. Non-ASCII text,
  UTF-8 letters included, therefore reads as escapes. A host that matches on message
  text must re-check its patterns; several keyref and validation messages were also
  reworded.
- **Generated help prints a control character as an escape.** `generate_help`
  renders a control character in a name, a description, an allowed value or the
  program name as an escape such as `\x1b`, so the text cannot drive the terminal
  that shows it. Under a concrete repeated anchor it now lists the flags beneath
  the anchor.
- **A token that never closes names the quote left open.** When a `'` or `"`
  opened inside a token is still open where the value ends, and a `}` follows
  that quote, the load error says so: `${abs:a/absent ?? it's}` fails with
  `unterminated ${ in value: ' at offset 20 is never closed`, where 0.4.1
  reported the bare `unterminated ${ in value`. A value that only lacks its `}`,
  such as `${env.HOME is Bob's dir`, keeps the plain message. The offset counts
  from 0 into the scanned text: the value itself, a resolver's or tokenizer's
  output from its first `${`, or a first-pass function argument after its quotes
  are stripped. A host matching the old text by prefix still matches.

### Schema API

- **`merge_mode::wholesale_replace` is now `merge_mode::replace_by_ordinal`.** The
  old enumerator is gone under every spelling &mdash; there is no alias and no
  deprecated form &mdash; so a translation unit that names it no longer compiles.
  The rename itself is a compile error, not a behavior change: the mode is still
  the default. What the mode does changed separately in this release &mdash; it
  now replaces, whole, only the instances a higher layer supplies; see the first
  Collections entry. Only code that spelled the default explicitly is affected; a
  schema that never named a merge mode needs no edit. The new name states the axis
  the replacement runs on, beside its sibling `replace_by_key`. Six Catch2 tags
  moved with it, from `[wholesale_replace]` to `[replace_by_ordinal]`, so a local
  script that filters tests on the old tag now selects nothing and says nothing.

### Building and consuming nucleus

- **Building nucleus now requires CMake 3.25, up from 3.24; consuming an installed
  package still requires only 3.21.** nucleus declares pugixml, `{fmt}` and Catch2
  with `SYSTEM` on `FetchContent_Declare`, which CMake 3.24 does not understand: it
  hands the keyword on to the clone step, so a configure that has to fetch any of
  the three fails. A configure that fetches none of them, finding each one it needs
  already installed, succeeds under 3.24. 3.25 is the first version that reads the
  keyword as declared. Consuming an installed package is unaffected and keeps its
  own lower minimum.
- **An installed package now declares the formatting backend it was built with.**
  The install tree carries `nucleus/detail/format_backend.h`, defining
  `NUCLEUS_USE_STD_FORMAT` to the answer settled when nucleus was configured, and
  `nucleus/format.h` branches on that rather than on the consuming translation
  unit's own `__cpp_lib_format`. The two can disagree: a standard library that
  provides `std::format`, consuming an archive built against the `{fmt}` fallback,
  previously gave `nucleus::format` one meaning in your translation units and
  another in the archive's. A consumer now compiles against the archive's choice
  whatever its own library advertises.
- **A package built with `std::format` no longer compiles for a consumer whose
  standard library lacks it.** This is the one pairing that cannot work: the
  archive carries `std::format` in its interface, and `nucleus/format.h` now stops
  such a translation unit with an `#error` naming the mismatch wherever the
  consumer's standard library has no `<format>` header. A library whose `<format>`
  is present but unusable (libc++ 14-16, an MSVC mode without it, an Apple
  deployment target below 13.3) passes that check and fails later, inside
  `<format>` or at the call. Under 0.4.1 the consumer's own
  `__cpp_lib_format` test quietly selected `{fmt}` and compiled against a different
  backend than the archive's. Build the package with the consumer's standard
  library, or configure it with the `{fmt}` fallback.
- **The build selects `std::format` only where it formats a floating-point value.**
  The configure probe now compiles a `std::format` call on a `double`, where 0.4.1
  checked `__cpp_lib_format` alone. libc++ can define `__cpp_lib_format` while a
  macOS deployment target below 13.3 marks floating-point formatting unavailable;
  such a toolchain now selects the `{fmt}` fallback where 0.4.1 selected
  `std::format`, and the package it installs declares `{fmt}` as its backend.
- **A top-level AppleClang build no longer fails on `-Wnrvo` or
  `-Wmissing-designated-field-initializers`.** The build silences each wherever
  the compiler accepts the flag. 0.4.1 silenced `-Wnrvo` only on upstream Clang 21
  and later, and left the designated-field subgroup to
  `-Wno-missing-field-initializers`, which AppleClang does not extend to it. On an
  AppleClang carrying either warning, a top-level build, where warnings are errors
  by default, failed on it.
- **pugixml 1.15 and `{fmt}` 11 are now discovery floors for the build.** The build
  asks `find_package` for those versions, so a distro-supplied pugixml or `{fmt}`
  below them is no longer linked: FetchContent clones the pinned release instead,
  which needs network access. A populated copy below the floor, and one whose
  version cannot be read, fail the configure.
- **`NUCLEUS_INSTALL` gates nucleus's install and export rules, and defaults off
  when nucleus is vendored.** A project that vendors nucleus and installs its own
  executables no longer has to keep a vendored dependency's install rules on just
  to satisfy an export set that dependency is not in. One shape still needs them
  on: if your own export set holds a static library that links nucleus, the private
  link survives in the exported interface and the identical export error moves one
  level up. Configure with `-DNUCLEUS_INSTALL=ON` in that case.
- **Configuring a top-level nucleus clone now sets its `core.hooksPath`.** When
  nucleus is the top-level project of a git clone, configure points that clone's
  `core.hooksPath` at `.githooks`, unless it already names another directory; the
  pre-commit hook there measures each staged unit against the size ceilings, and
  skips with a warning when `ctags` or `jq` is missing. Pass
  `-DNUCLEUS_INSTALL_GIT_HOOKS=OFF` to leave the clone's configuration alone. A
  vendored or fetched nucleus never touches it.

### Additions

- **Every shipped emitter can render into an owned string.** `nucleus::argv`,
  `nucleus::env` and `nucleus::xml` each add free `render_template` and
  `render_document` functions, taking the arguments of their `emit_*` counterparts
  without the stream, and each `emitter` type adds the members
  `render_template(space)` and `render_document(config, space)`. Each returns
  `expected<std::string, error>` holding the complete, validated document, so a host
  can inspect, store or deliver it itself. The XML module also adds
  `render_document_schema_blind(config, space_name)`.
- **`nucleus/utility/escaped_text.h` is a new public header.**
  `nucleus::escaped_text(text)` returns the text with every byte outside printable
  ASCII, and the backslash, written as an escape such as `\n` or `\x1b`: the form
  nucleus uses when a diagnostic quotes untrusted text, so a host can quote such
  text in its own messages the same way. `nucleus/utility/display_controls.h` is
  installed beside it and holds the classifier nucleus applies to host text it
  draws in help and completion output &mdash; C0 and C1 controls, DEL and the
  Unicode `Bidi_Control` set, recognized by UTF-8 sequence &mdash; but its functions
  live in `nucleus::detail` and remain implementation detail.
- **The read headers compile without RTTI.** `nucleus/config.h`,
  `nucleus/identity.h` and `nucleus/query/query.h` no longer use `typeid`, so a
  translation unit compiled with `-fno-rtti` can include them;
  `nucleus/config_node.h` already could. Under 0.4.1, `config::get_as` and the
  `owner_token` comparison used `typeid`, and `query.h` reached the latter.
- **A typed ordinal now completes the rest of a repeated-container flag.** In the
  generated bash completion, `--cluster-node-3-<TAB>` offers `--cluster-node-3-port`,
  a value after it completes as it does for the unnumbered flag, and a flag crossing
  two repeated containers takes an ordinal for each. 0.4.1 matched the typed word
  only against the literal `--cluster-node-*-port`, so once an ordinal was typed it
  offered nothing.
- **`nucleus::provenance` adds `last_inheritance_layer_of(key)`.** Beside
  `first_inheritance_layer_of`, it returns a `const std::size_t *` to the ordinal
  of the last inheritance-chain layer that wrote the key, or null when no chain
  document wrote it. An overwrite by a flat source leaves it in place.

## 0.4.1

This release closes a large backlog of silent failure modes. In almost every case
the old behavior accepted, dropped, or mis-resolved something without a diagnostic
and the new behavior now reports it &mdash; a load, a schema build, an emit, or a
build that was previously accepted may now fail with a clear error. One entry (the
precedence-inversion fix) instead changes resolved values silently; it is called
out as such. Read the group that matches what you use before you upgrade.

### Tokenizer

- **Pass-1 substitution budget is now enforced.** A load that performed more than
  2500 first-pass `${...}` substitutions was previously expanded without bound;
  it now fails with a budget error. Note the divergence: the first pass is capped
  at 2500 while the second pass keeps its 10000 cap. A benign but genuinely large
  configuration that trips the first-pass cap is not a bug in your document &mdash;
  raise the ceiling with the `load_options.expansion_budget` knob (a value of `0`
  selects the 2500 default).
- **A duplicate named tokenizer argument is now rejected.** Passing the same
  argument name twice was previously accepted silently, with the last occurrence
  winning. It is now an error at the call site.
- **An unterminated `${` token now fails loudly.** A first-pass value containing an
  opening `${` with no closing brace was previously passed through as raw literal
  text; it is now a parse error. There is no literal-brace escape yet, so a value
  that legitimately contained the characters `${` now fails &mdash; rewrite it to
  avoid the sequence until an escape mechanism lands.

### Schema and validation

- **`allowed_values` is now enforced under repeated containers.** A constrained
  value nested inside a repeated container was previously left unvalidated; its
  allowed set is now checked on every instance.
- **`unique` is now enforced under repeated containers.** A uniqueness constraint
  nested inside a repeated container was previously unenforced; duplicates across
  instances are now rejected.
- **Re-declaring an element on schema attach is now rejected.** A second
  declaration of the same element was previously absorbed silently. It is now an
  error at schema-build time, so a schema build that used to be clean can now fail
  &mdash; remove the redundant declaration.
- **Float parsing is now locale-independent and rejects hexadecimal.** On the
  Apple libc++ path, a floating-point value was parsed through the active C
  locale and would silently accept a hexadecimal float. Parsing is now fixed to
  the C locale and rejects hexadecimal input, so a value that used to misparse
  under a non-C locale now parses consistently or fails loudly.
- **An empty constraint-group surface is now gated.** A constraint group declared
  with no members was previously accepted as a no-op; it is now rejected at
  declaration.
- **A value-conditioned rule now resolves the correct instance.** Under a repeated
  container, a rule keyed on another value's value previously matched against the
  wrong instance silently. It now performs an instance-indexed lookup and matches
  the same instance.
- **A digit or bracket command-line delimiter is now rejected.** A `cli_delimiter`
  set to a digit or a bracket character was previously accepted and would corrupt
  parsing; such a delimiter is now rejected at configuration time.
- **An owner token now requires a `noexcept`-comparable payload.** This is a
  compile-time break: a payload whose comparison operator can throw no longer
  satisfies the owner-token contract. Mark the comparator `noexcept`.

### Source loading, XML fidelity, and emit

- **The emitter now reports errors through a return channel.** The emit entry
  point returned `void` and could not signal failure; its signature is now
  `expected<void, error>`. This is an API break: callers must inspect the
  returned result. Emit failures that were previously invisible are now surfaced.
- **Malformed and injection-shaped source input now fails loudly.** Several paths
  that silently accepted or absorbed malformed input &mdash; including a newline
  embedded in a flat key &mdash; now report a malformed-source error instead of
  producing a quietly wrong tree.
- **Silent value loss on XML round-trip is closed.** A root-anchored leaf,
  text carried directly on a repeated container, and a whitespace-only value or
  CDATA section on a repeated container were previously dropped on the way out
  and back; all now round-trip intact.
- **A whitespace-only value now round-trips instead of collapsing to empty.** Such
  a value is now emitted inside a CDATA section, so it reloads as the original
  whitespace rather than as an empty string.

### Resolution

- **An unaddressable node now surfaces a diagnostic.** A resolution that could not
  address a target previously returned silently; it now reports the condition.
- **A malformed key path is now an error.** A key path that could not be parsed
  was previously ignored silently; it now fails with a diagnostic.
- **A precedence inversion is corrected.** Two sources at the same layer could
  resolve in the wrong precedence order; the ordering is now correct. Unlike the
  other entries here this one changes resolved values *silently* &mdash; no
  diagnostic is emitted &mdash; so re-verify the resolved output of any
  configuration that layers two sources at the same rank.
- **A same-rank duplicate under a uniting merge is now handled loudly.** Merging
  two same-rank entries under the `unite` mode previously resolved silently; the
  collision is now surfaced.
- **The inheritance-admissibility exemption on the security seam is tightened.** A
  path that could bypass the admissibility check on the inheritance seam is
  narrowed, closing a silent exemption.
- **The flat-grouping invariant is now enforced.** A grouping violation that was
  previously tolerated is now rejected.

### Configuration facade and builder

- **A malformed keyspace path is now rejected at both seams.** An anchor whose
  keyspace path was malformed was previously re-anchored silently at the root.
  It is now rejected loudly at registration *and* at the schema attach seam.
- **A spent builder now throws instead of yielding a divergent space.** Calling
  `name()` after `build()`, or calling `build()` a second time, previously
  produced a silently divergent sealed space. Both now throw.

### Documented XML round-trip behaviors

These two are not silent-to-loud conversions; they are lossless, idempotent, and
deliberate, and are recorded so they are not mistaken for defects.

- An empty unnamed configuration round-trips to a single empty configuration
  entry. The result is idempotent on a second pass.
- A multi-root unnamed configuration gains a configuration keyspace prefix from
  the emit wrapper. The result is idempotent on a second pass.

### Building nucleus

- **A top-level build of nucleus now treats warnings as errors.** When nucleus is
  the top-level project, `NUCLEUS_WERROR` defaults on and nucleus's own targets
  compile with `-Werror`, or `/WX` under MSVC, so a warning a compiler raises in
  nucleus's code fails the build. Previously its warnings were never fatal.
  Configure with `-DNUCLEUS_WERROR=OFF` to keep them non-fatal. A nucleus pulled in
  through `add_subdirectory` or FetchContent leaves the option off, so its warnings
  never fail the consuming project's build; `-DNUCLEUS_WERROR=ON` opts in.

## 0.4.0

No build ever reported 0.4.0: the version nucleus declared stayed 0.2.0 until 0.4.1.

Apart from the one entry below, this release adds API and leaves the behavior of
an existing schema unchanged.

### Schema API

- **`schema_element` has two new members after `repeated`.** `merge` and
  `keyref_into` sit between `repeated` and `allowed_values`, so code that sets
  `allowed_values`, `converter` or `type_identity` by position in an aggregate
  initializer no longer compiles. The factory functions and designated
  initializers are unaffected, and the default, `merge_mode::wholesale_replace`,
  keeps the cross-layer behavior 0.3.1 had.

## 0.3.1

No build ever reported 0.3.1: the version nucleus declared stayed 0.2.0 until 0.4.1.

### Tokenizer

- **A tokenizer function now takes named arguments only.** The positional call
  form is gone, so a document value such as `${string.upper(x)}` fails the load
  with `errc::unresolved_token`: every argument is written `name=value`. The
  built-in functions take `value=` (`upper`, `lower`, `trim`, `length`), `value=`,
  `from=` and `to=` (`replace`), and `value=`, `pos=` and an optional `count=`
  (`substr`); `concat` takes a list, as in
  `${string.concat(values=['a', 'b'], separator='-')}`, with `separator=` optional.
- **A host tokenizer function declares its arguments.**
  `tokenizer_builder::add_function` takes a `std::vector<arg_spec>` between the
  name and the callable, and the callable receives a `const named_args &` where it
  received a `std::span<const std::string>`; `function_resolver` is now
  `named_function_resolver`. Code written against the old form no longer compiles.
  The call is now checked before the callable runs: an unknown argument name
  fails with `resolve_errc::unknown_argument`, suggesting the nearest declared
  name, an absent required one with `missing_argument`, and a value that does not
  convert to its declared type with `type_mismatch`.
- **`resolve_errc::arg_count_mismatch` is gone, and the codes after it moved.**
  `unknown_argument`, `missing_argument` and `type_mismatch` take its place, and
  the enumeration carries no explicit values, so `out_of_scope_context`,
  `cyclic_reference`, `depth_exceeded` and `budget_exceeded` each moved up by two.
  Code that names `arg_count_mismatch` no longer compiles, and a code stored or
  compared as a number now names a different failure.

## 0.3.0

No build ever reported 0.3.0: the version nucleus declared stayed 0.2.0 until 0.4.1.

This release renames the core vocabulary, gives every failure a typed error code,
and makes a repeated container hold its instances. The rename, the typed error
model and the removed collection API stop code from compiling. The Collections
group, the reads of a repeated path, a renumbered error code, the retained
primary-key leaf, XML CDATA values and the argv emitter's flag spelling instead
change results or emitted text *silently* &mdash; no diagnostic is emitted
&mdash; so re-verify the output of any configuration with repeated or keyed
containers, and of any program that writes argv flags. A flag spelled with `/`
and an XML document nested past a depth cap now fail the load, and an installed
package asks for minimum dependency versions. The rest refuse, at registration,
schemas that were accepted before.

### Vocabulary

- **`configuration` is now `config`, throughout.** `nucleus::configuration`,
  `configuration_space` and `configuration_space_builder` are now `config`,
  `config_space` and `config_space_builder`; the `configuration_source` concept
  and `configuration_source_batch`, `_result` and `_error` are now
  `config_source`, `config_source_batch`, `config_source_result` and
  `config_source_error`; and
  `nucleus::load` is now `nucleus::load_config`. The headers moved with them, to
  `nucleus/config.h`, `nucleus/config_space.h` and `nucleus/config_source/`. No
  alias keeps an old name, so code that uses one no longer compiles.

### Errors

Both entries stop code from compiling, and the first also changes logged text.
They use the names of this release; see Vocabulary.

- **Every public result channel now carries a `nucleus::error`, not a string.**
  `load_result`, `registration_result`, `gate_result`, `config_source_result`,
  `extension_result` and `config::get_as` and `get_all_as` report a
  `nucleus::error`: a code from the new `nucleus::errc`, which the 0.2.0 version
  bump did not have, and the reason as `message`. Code that compares, assigns or
  appends the error as a `std::string` no longer compiles; read `message`, or
  branch on `code`. A host source whose `pull()` returns `unexpected` of a
  string no longer compiles either: it returns a `config_source_error` naming a
  code. Streaming the error still compiles, but `operator<<` now writes
  `code: message`, as does the new `to_string(error)`, so the text you log gains
  a prefix without a diagnostic. A registration policy's verdict and a host
  converter still return plain strings; nucleus attaches the code.
- **`registration_result` and `extension_result` hold `void` on success.** They
  were `expected<std::monostate, std::string>` and are now
  `expected<void, error>`, so code that builds one from `std::monostate{}` or
  reads a `std::monostate` out of `value()` no longer compiles.
  `registration_ok()` still builds the success value.

### Reading a resolved configuration

- **An unindexed read of a repeated path no longer returns a value.** `get` on a
  repeated leaf, or on a path beneath a repeated container, returns no value where
  it returned the last one; `get_as` reports `errc::index_required`, naming the
  container, where a repeated leaf reported `errc::mismatched_type`. Read one
  instance as `tags[1]` or `node[0]/port`, or gather them with `get_all`. `keys()`
  and `size()` now list and count each instance, as `tags[0]` and `tags[1]`,
  where they listed the repeated path once.
- **`config::collection_provenance_of` and the collection constructors are
  gone.** Each instance carries its own origin, read through `provenance_of` on
  its indexed path, and the `config` constructors taking a collection map were
  removed. Code using either no longer compiles.
- **Inserting `errc::index_required` moved two codes.** It sits after
  `absent_key`, and the enumeration carries no explicit values, so
  `missing_converter` and `mismatched_type` each moved up by one. Nothing reports
  the change: a code stored, logged or compared as a number now names a different
  failure. Code upgrading from the 0.2.0 version bump has no such numbers to
  re-check, since `errc` itself is new in this release.

### Collections

These change resolved values *silently* &mdash; no diagnostic is emitted.

- **A container declared `repeated` now holds one instance per element.** Three
  sibling `<node>` elements resolve to `cluster/node[0]/...` through
  `cluster/node[2]/...`, in document order, and nested repetition composes, as in
  `node[0]/route[1]/port`. Previously `repeated` took effect only on a leaf: the
  siblings collapsed onto one path, the last one winning.
- **A document that supplies a repeated container replaces it whole.** A layer
  supplying any instance removes every instance the lower layers supplied: a
  one-instance override of a three-instance base resolves to one instance, and a
  field the override omits is not taken from the base. Previously the collapsed
  paths merged key by key. 0.4.2 narrows the rule to the instances a layer
  addresses; see its first Collections entry.
- **A source key carrying a malformed instance index is dropped.**
  `key_path::parse` now refuses a segment that carries `[` without being an index
  &mdash; `node[]`, `node[x]`, `node[01]`, `[0]`, or an index of more than 18
  digits &mdash; where it read the segment as an ordinary name. A load skips a key
  that does not parse, without a diagnostic, so such a key, which used to be
  stored as written, now vanishes. 0.4.1 turned the skip into a load failure.

### Primary keys

The first entry changes resolved values *silently*.

- **The selected strain's primary-key value is now a resolved leaf.** With `name`
  as the primary key of `cluster/server`, selecting the `web` strain leaves
  `cluster/server/name` holding `web`, where the value used to vanish in the
  slice, and `keys()` lists it. `xml::emit_document(config, out, space_name)` and
  `xml::emitter` now write it as a `<name>web</name>` child; the new overload
  taking a `schema_projection` writes it once, as the attribute.
- **A primary key may not sit under a repeated container.** A primary-key element
  whose container, or any ancestor of it, is declared `repeated` is refused with
  `errc::rejected_registration`. Previously the schema was accepted, since
  `repeated` had no effect on a container.
- **A keyed container may not take a reserved tokenizer name.** A primary-key
  element whose container is named `env`, `string`, `abs`, `rel`, `scope`, `file`,
  `dir` or `self` is refused with `errc::rejected_registration`. Each keyed
  container now names a tokenizer of its own, as in `${server.name}`, and these
  names are taken.

### Registration

- **An element name may not open with a digit.** `register_element` refuses such
  a name with `errc::rejected_registration`: on the command line a digit-led
  segment reads as an instance index.

### Sources

The first entry changes resolved values *silently*.

- **An XML value written as a CDATA section is now read.** An element such as
  `<host><![CDATA[a<b]]></host>` now resolves `host` to `a<b`. Previously it was
  not taken for a text leaf, and its value vanished without a diagnostic. A
  primary-key field written as CDATA now names its instance, where the instance
  was read as though it had no key.
- **An XML document nested too deeply now fails the load.** An element more than
  64 levels below the document root is refused with `errc::malformed_source`.
  Previously the document loaded, or, nested deeply enough, overflowed the stack.
- **A `runtime_source` may set a repeated path more than once.** Two `set` calls
  on one repeated field now resolve to both values in order. Previously the load
  failed, reporting that the source does not support `duplicate_keys`.

### Command line

The first entry changes emitted text *silently*; the second turns a previously
clean load into a failure.

- **The argv emitter now writes flags with `-`, not `/`.** `argv::emit_template`
  and `argv::emit_document` render the path `server/port` as `--server-port=`,
  where they wrote `--server/port=`. That is the flag shell completion already
  offered and `argv_source` already read. The delimiter is now a
  `cli_delimiter`, `-` by default, which `argv_source::delimit_with`, the argv
  emitter and `generate_completion` each take, and which must agree across them.
- **A flag carrying `/` is refused under the default delimiter.** `argv_source`
  read `--server/port=80` as `server/port`; it now fails the load with
  `errc::malformed_source`, as does `normalize_arg`, and so does a file of flags
  the 0.2.0 emitter wrote. To keep `/`, hand `cli_delimiter::parse("/")` to the
  source, the emitter and the completion generator alike; `-` then no longer
  separates segments.
- **`argv_source` now declares `nesting` and `duplicate_keys`.** A schema with
  nested or repeated elements now loads from argv alone, where the capability
  gate refused it with `errc::unmet_capability`, and a repeated flag such as
  `--tag=a --tag=b` gives a repeated field both values, where the load failed.
  `argv_source::descriptor()` and `check_capabilities` report the change.

### Building nucleus

- **An installed package now asks for pugixml 1.15 and `{fmt}` 11.** The package
  configuration passes those minimum versions to `find_dependency`, where it
  accepted any version, so a consumer whose pugixml, or whose `{fmt}` where the
  package uses the fallback, is older fails at `find_package(nucleus)`.
- **nucleus's libraries are now built position-independent.** A static nucleus
  linked into a consumer's shared library failed to relocate on Linux; it now
  links.
- **`NUCLEUS_BUILD_SANITIZER` now adds UndefinedBehaviorSanitizer.** The new
  `NUCLEUS_SANITIZER` cache variable selects `address`, the default, which pairs
  AddressSanitizer with UndefinedBehaviorSanitizer, or `thread`, for
  ThreadSanitizer. A sanitizer build that was clean can now report undefined
  behavior.
