# Catch2 tests

Run the application build and tests with:

```text
python build_multi.py --test
python build_multi.py --test --build-type debug
```

The workflow requires Python, CMake 3.20 or newer, a C++20 compiler, and the
normal application build dependencies (including Qt 6 Widgets on Linux).
When Catch2 3 is not already available to CMake, configuration downloads
the Catch2 3.7.1 release archive and verifies its SHA256 checksum. Network
access is required on the first test build; Git is not required.
An installed Catch2 3 can instead be supplied via CMake's normal
package search paths, such as `CMAKE_PREFIX_PATH`.

After a successful build, the script runs Catch2 once with `--durations yes`,
printing every independent case's name and execution time. A failure makes
the script fail before `--run` starts the application. This avoids paying
executable-startup overhead separately for every case. Normal builds do not
enable tests or fetch Catch2. As with other builds, the script updates the
About version and debug setting.

CTest still discovers each Catch2 test case individually for IDE/CI use.
Using CTest launches one process per case; this can be substantially slower on
Windows systems with high process-startup latency. Cancelling a command in the
Python workflow stops its owned process tree and waits for termination, so
abandoned test processes do not keep the executable locked.
The Python build-script tests are separate from this Catch2 workflow; run
them with the unittest command below.

## Test organization

Tests live only under `tests`, separate from production sources in `src` and
headers in `include`. C++ test files use the `*Tests.cpp` suffix; subdirectories
mirror the area under test.

### Unit test standard

- One independently named and reported scenario per test, not one assertion.
- Use multiple checks for closely related outcomes of that scenario: for example,
  a GIVE transfer should check both the source debit and the destination credit.
- Keep independent inputs and error paths in separate cases, rather than bundling
  them with Catch2 `SECTION`s, Python `subTest`s, or loops over test cases.
- Mock collaborating domain classes and external operations. Unit tests must
  not exercise real repositories, filesystem operations, or build processes.
- Give each test fresh state; do not use or modify the production singleton.
- Keep checks focused and readable; avoid omnibus cases with tens of assertions
  spanning unrelated behaviors.

### GIVE context-menu actions

On both Win32 and Qt, successfully creating orders through **Give to unit** or
**Give all items** automatically saves the editor through the normal Save Orders
workflow, including recalculation and order warnings. Cancelling either dialog
does not create GIVE orders.

### PROMOTE structure warnings

PROMOTE compares the issuer's and target's projected structures and region
coordinates after ENTER, LEAVE, MOVE, and ADVANCE orders. Arriving units may be
promoted; units leaving the structure produce a warning. A structure number
match in a different region does not count as the same structure. Structure
projections are recomputed when orders change.

`Function/OrderWarningServiceTests.cpp` covers arrivals, departures, combined
orders, matching structure numbers in different regions, and removing a
departure order, using mocked units and repositories.

### Map unit errors

The map tab's unit Errors list shows only error events for the selected unit
whose month and year match the latest loaded report. A clean latest turn shows
an empty list rather than falling back to historical errors. Error history
remains stored. Both UIs use the shared filter in `AppDataUtils`; `[UnitErrors]`
cases in `Function/AppDataUtilsTests.cpp` cover period, unit, and event-type
filtering and missing report periods with mocked repositories.

### Faction type allocations

The Factions tab shows a two-column **Type / Value** list. Double-click a value
to edit it on Win32; edit the Value cell on Qt. The list's **Save** creates one
`FACTION type points ...` order on the selected **Faction Command Unit**.
Existing allocations are consolidated there, including after changing the
command unit or saving orders in the map editor. When duplicates exist, the
command unit's last allocation takes precedence; a newly saved unit's allocation
takes precedence during an order edit.

Pending orders supply the displayed values without overwriting the latest report
values. **Reset** removes FACTION orders from all units of the faction and restores
the reported allocation. Values must be nonnegative integers. Totals above
**Max faction type points** (default 5) show a warning but can still be saved;
the designated command unit also receives an order warning.

`Function/OrderBusinessLogicTests.cpp` covers allocation generation, parsing,
consolidation, command-unit relocation, reset, invalid input, and preservation
of report values using mocked factions and units. `Function/OrderWarningServiceTests.cpp`
covers exceeding the configured limit, the exact boundary, and warning removal.

`Data/AppDataTests.cpp` uses constructor-injected repository mocks and mocked
structure information. CSV inputs and flying-flag decisions remain separate
scenarios. One clear scenario checks dispatch to all repositories; another
checks preservation of configured settings. Cases are tagged `[AppData]`.
Tax-per-person validation rejects zero and negative amounts without changing
the previously configured value.
The production singleton still creates and uses real repositories.

`Unit::getMoves()` and `UnitNew::getMoves()` select their movement mode from the
first MOVE, ADVANCE, or SAIL order, ignoring other units' FORM blocks. NEW units
read their own FORM block from the origin's orders. SAIL uses only ship speed
(`shipSpeedHexesPerMonth`), never men or mount speed. Fleets use the slowest
positive-count ship; an unknown ship definition or nonpositive speed makes the
rate 0 without a land-speed fallback. A unit without an effective ship also has
SAIL rate 0. Single ships without fleet entries use the structure's item token
(or the legacy item-name lookup when no token is available). Missing NEW origin
orders are logged and return 0 because the movement mode cannot be determined.

Other movement uses post-order inventory and maximizes the lowest effective move
rate among positive-count men items. Each mount can
carry one man: the fastest mounts are assigned to the slowest men first, and
men never use mounts slower than their own movement. One unmounted slower man
still limits the whole unit. Unneeded mounts do not reduce movement. Weight and
cargo capacity are not considered here; they belong to the overloaded status.
Items that are neither men nor mounts, and unknown item definitions, are ignored.
A zero-rate man limits movement to zero unless mounted; no known men also means
zero. Empty post-order inventory never falls back to reported inventory.
Both methods offer an AppData overload for injected callers and tests, so ship,
structure, item, and origin-order lookups use the supplied context.
`Data/ItemRepositoryTests.cpp` covers the shared movement calculation, mount
coverage, mixed speeds, and large counts with mocked items and lookups;
`Function/UnitCapacityUtilsTests.cpp` covers post-order inventory selection,
SAIL dispatch, fleet speeds, unknown data, and FORM handling with mocked
repositories and ship items. These cases are tagged `[Moves]` and `[Sail]`.

Region entry costs are configured in the **Region movement costs** settings
table and persisted in `regionMovementCosts`. Ocean, Plain, Lake, and Desert
default to 1; Forest, Mountain, Swamp, Jungle, Tundra, Cavern, Underforest, and
Tunnels default to 2. Costs must be positive integers or -1 (unknown). Terrain
names are case-insensitive. Report parsing registers new terrain types from
both region headers and exits with cost -1, preserving existing overrides.
New entries are saved during report import; save failures are reported.
In Win32, double-click a table row to edit its cost; in Qt, edit the Cost cell.
Settings windows are resizable. Win32 expands the lists and movement-cost table
with the window and provides horizontal/vertical scrolling when the content
does not fit, including mouse-wheel vertical scrolling. The creature-faction
setting occupies its own row rather than overlapping the data-file path.
Qt scrolls the settings content while keeping Apply, OK, and Cancel visible.

`Region::getMovementCost()` reads the live settings; the AppConfig overload
supports explicit contexts. Both accept a `sailing` flag (default false):
sailing entry cost is always 1, regardless of terrain or its configured cost.
Origin-aware overloads apply the MOVE/ADVANCE road discount: the origin must
have a road towards the destination and the destination must have a road back,
on the same map level. Entry cost is then halved, rounded up, with a minimum
of 1. Unknown terrain cost remains -1 even with connecting roads. Overloads
without an origin return the base cost. The explicit origin-aware overload
accepts AppConfig and StructureRepository dependencies for testing.
`AppData::setAppConfig()` binds the application's
settings to warning checks and report imports. Unbound data contexts have
in-memory defaults without automatic configuration-file writes.
MOVE and ADVANCE warnings check entered regions along the existing
movement-path calculation, including FORM orders on their NEW units. Departure
terrain is not charged. SAIL never warns about unknown terrain costs, including
inside FORM blocks. Unknown land costs prompt the user to update settings;
updating a cost and applying settings refreshes the warnings. Reported region
coordinates are not changed.

Map arrows in both UIs spend the selected unit's movement rate step by step,
including connecting-road discounts. Affordable MOVE/ADVANCE steps stay green;
affordable SAIL steps stay blue. The first unaffordable step and all following
steps are red, without movement-budget warnings. Overload and insufficient sailing
crew remain red and override unknown information. Invalid sailing steps turn red
from the invalid step onward, not for the entire previously valid route. Unknown
land terrain costs or missing region information make that step and the
remaining route gray, with warnings requesting the missing information.
Arrows into unreported hexes are drawn geometrically rather than omitted.
Cost lookups, connecting roads, and warnings respect horizontal map wrapping.
MOVE/ADVANCE into ocean or lake without any post-order item granting swimming
capacity is red (including following steps) and produces a warning; SAIL is
exempt. A swimmer's zero free capacity does not mean it lacks swimming ability.
FORM blocks use the NEW unit's own movement rate and inventory.

Non-flying SAIL permits water-to-water, water-to-land, and land-to-water steps,
but never land-to-land. After entering land within one SAIL order, a ship must
reverse its entry border when leaving; it cannot cross land between different
water borders. A ship starting the order on land may depart through any water
border because no entry border from a previous order is assumed. Flying ships
are exempt from both terrain restrictions, but still spend movement points.
Missing region information makes the rest of a sailing route gray and produces
an information warning, even though sailing terrain cost is always known to be 1.

Flight is one classification, not an airborne/grounded toggle. Every
positive-count vessel must have reported flight capacity greater than zero;
an unknown vessel cannot qualify a fleet as flying. Structure queries, ship
capacity selection, and both map views use this rule. The two ShipCapacities
flight fields are retained as equivalent values.
GIVE warnings check ships in the issuer's owned ship/fleet rather than ordinary
unit inventory. Giving ships can form a recipient's new fleet or add to their
owned fleet. Mixing flying and non-flying ships warns on the giver. Quantity,
ALL, ALL EXCEPT, NEW recipients/issuers, and earlier checked ship transfers are tracked
without changing reported fleet data. Being aboard someone else's fleet does
not make the recipient its owner.

`Function/MapUtilsTests.cpp` has `[MovementBudget]` cases for exact budgets,
expensive steps, roads, unknown information, overload precedence, sailing,
water entry, and horizontal wrapping. Warning tests cover missing region
information and non-swimmer water entry, including FORM, without adding
movement-budget warnings.
`[SailRoute]` cases cover coastal reversals, land crossings, flying exemptions,
missing information, and border identity across wrapping. `[Fleet]` warning
cases cover incompatible ship transfers and fleets created by previous gifts.
`AppConfigTests.cpp`, `Data/RegionTests.cpp`, and
`Function/OrderWarningServiceTests.cpp` include focused `[MovementCost]` cases
for registration, normalized names, invalid costs, live overrides, connecting
roads, rounding, destination
warnings, and FORM handling without filesystem operations.

Monthly maintenance settings default to 10 silver per non-LEAD man and 50 per
LEAD. Both settings dialogs expose these positive integer values. Configuration
persists them as `maintenancePerMan` and `maintenancePerLeader`; older files
receive the defaults when loaded. The Maintenance overview uses these rates
without deducting maintenance from simulated inventories. `AppConfigTests.cpp` covers invalid maintenance
costs and preservation of the configured cost on rejection without filesystem
operations.

`Function/MapUtilsTests.cpp` covers the 9 o'clock unit-presence marker using
mocked units, repositories, and main-faction attitudes. Red (creature, hostile,
or unfriendly) takes priority over gray (neutral or unknown affiliation), which
takes priority over green (friendly or allied). Main-faction units do not create
a marker. Declared attitudes override the main faction's default attitude;
unknown affiliations remain gray regardless of that default.

`Data/BattleTests.cpp` covers identifier word ordering, zero-padding, unsigned
boundaries, source failures, and separation of damaged units, participants,
and spoils. Identifier words are supplied by a mock; tests do not use real
randomness. Production default construction retains the random identifier
source. Cases are independently reported and tagged `[Battle]`. Trivial
scalar getters/setters and compiler-generated copy/move operations are not
tested separately. Explicit cloning is checked for identifier preservation,
participant data, and independence from later source changes.

`Data/BattleRepositoryTests.cpp` tests the real repository with mocked battles,
not real battle data accessors. Cases cover insertion and duplicate rejection,
identifier lookup, period validation and ordering, latest-period output handling,
exact period and region matching, both sides' damaged units and participants,
invalid unit IDs, searching later battles, clearing, and deep-copy behavior
including clone failures. Cases are independently reported and tagged
`[BattleRepository]`.

The repository's existing `add(Battle)` API still accepts report values.
The `add(std::unique_ptr<Battle>)` overload owns polymorphic battles without
slicing; null input throws and rejected duplicates are destroyed. Repository
copies call `Battle::clone()` to own independent objects; derived battles must
override it to preserve their dynamic type. Mock constructors use a deterministic
identifier-word source, and every repository-used query is overridden.
Period listings omit invalid dates; exact period lookup intentionally retains
its existing behavior of matching stored dates without validation.

`Data/CommandsTests.cpp` exercises Commands with mocked AppData, repositories,
units, new units, orders, regions, items, skills, structures, and ship metadata.
Skill-level conversion is mocked through SkillRepository. Cases cover keyword
configuration, parsing, snapshot and coordinate filtering, GIVE/TAKE and outgoing
transfer previews, study and teaching, regional income and markets, production,
transport, naming, display-only commands, and claim summaries. Each scenario is
independently reported and tagged `[Commands]`. Keyword tests restore the
previous configuration; simulation tests use fresh local mocks, never the
production singleton. Related outcomes such as income and regional-pool depletion,
study cost and training, or claim totals and issuer deduplication are checked
together.

TAX simulation uses the positive integer `taxPerMan` configuration entry
(default `50` silver per person). Both UIs apply it at startup. Tests cover
custom rates and regional-pool capping without capacity multiplication overflow.
Missing configuration entries are added with the default on load; invalid
amounts are reported as configuration errors. Edit the entry in
`atlantis_majordomo.config.json` next to the executable and restart to apply it.

Commands borrows order references through
`OrderRepository::getOrderReferencesForUnit`, so mocked orders are not copied
or sliced. Production storage and existing Commands entry points are unchanged.
Regression cases verify every study prerequisite at its required level and
safe new-unit transport/sailing. New-unit transport uses its own inventory and
requires an existing qualified caravanserai owner at the other endpoint; a
colliding regular-unit number must not supply ownership or inventory.

STUDY accepts only exact skill identifier tokens, matched case-insensitively.
Prefixes, display names, and punctuation-wrapped tokens are rejected without
charging silver, advancing skills, or receiving a TEACH bonus. Invalid skill
operands produce a syntax-error warning for regular and new units.

Unknown four-letter STUDY tokens are accepted without an unknown-skill warning,
even when absent from learned skills and the magic-only can-study list. Their
cost is estimated at 10 silver per person-month in previews and affordability
warnings, and normal training/TEACH advancement is previewed. Known skills retain
their reported cost and prerequisite checks. Prefixes and punctuation remain
invalid. `Function/OrderWarningServiceTests.cpp` covers acceptance and estimated
affordability; command tests cover charging, training, NEW units, and TEACH.

`Data/DataSerializerTests.cpp` tests saving and loading independently, with
one named scenario per `[DataSerializer]` case. Related fields from the same
record or configuration load are checked together instead of repeating an
identical load for each field. Distinct input shapes, compatibility cases, and
failure paths remain separate. AppData, repositories, and domain
entities are mocked. Injected `DataSerializer::Services` supplies memory-backed
streams and records post-load completion; no test opens real files, rebuilds
orders, or runs command simulation. The existing two-argument save/load APIs
still use real files and the normal post-load workflow.

Cases cover saved JSON fields and escaping, restored repository arguments and
model updates, report periods, settings, legacy structure metadata, skill/item
links, failed streams, exceptions, error messages, and completion/cleanup.
Event construction is delegated to the repository's period-aware `add` overload
so deserialization can be tested without constructing real collaborating events.
Regression cases also cover final primitive fields, braces in text and nested
objects, and both saved string-valued and numeric faction attitudes.

`Data/EventTests.cpp` covers Event construction with default and provided period
values, FNV-1a hash-based identifier calculation from unit, message, and period,
deterministic identifier stability, identifier differences for each parameter,
getters preserving stored values, error event flag mutability and defaults, and
edge cases including escaped characters, special characters, and period defaults.
Identifier edge cases verify that different inputs produce different hashes and
that the same input always produces the same hash. Cases are independently reported
and tagged `[Event]`.

`Data/EventRepositoryTests.cpp` tests the real repository with real event storage,
covering insertion via three overloads (Event value, minimal with auto-ID, and
full with period and error classification), size tracking, indexed access,
identifier lookup with success and not-found cases, unit ID lookup returning
multiple events and filtering errors, period lookup with exact matching and
empty results, available period listing in reverse chronological order with
deduplication, latest-period detection by year then month with invalid-period
filtering, latest events for a unit by its most recent report period, event
removal by identifier with failure handling, clearing, and incrementing event ID
assignment. Cases verify that error classification is preserved through storage
and lookup, that period filtering omits invalid months and years (zero or negative),
and that removal correctly updates size and releases identifiers for reuse.
All cases are independently reported and tagged `[EventRepository]`.

`Data/FactionTests.cpp` covers Faction construction with default and provided values,
all property getters preserving stored values, all property setters for mutable fields
(name, main-faction status, period month/year, password, resource counts, silver,
command unit, attitudes), attitude enumeration covering all five values (Hostile,
Unfriendly, Neutral, Friendly, Ally), declared attitude management with single,
multiple, update, and clear operations, and edge cases including negative and zero
faction numbers, empty names, and special characters in text fields. Cases verify
that attitude changes propagate correctly and that declared attitudes maintain
independence from the default attitude. All cases are independently reported and tagged
`[Faction]`.

`Data/FactionRepositoryTests.cpp` tests the real repository with real faction storage,
covering insertion with all parameter combinations, duplicate rejection by number,
indexed access and iteration order, lookup by faction number with success and failure
cases, main-faction detection and queries, updating faction names and main status,
removal by number with size verification and reuse of released numbers, clearing,
and persistence of mutable changes through lookup. Cases verify that all faction
properties including period information, attitudes, and resource counts are preserved
through repository storage, that duplicate numbers are rejected without size changes,
that removed factions are no longer findable, and that const and mutable lookup
variants both work correctly. Cases also verify that the repository uses a deque
to support pointer stability for Report references. All cases are independently
reported and tagged `[FactionRepository]`.

`Data/ItemTests.cpp` covers Item construction with all property combinations,
identifier token and item name storage, all property getters preserving stored values,
all property setters for mutable fields (name, plural name, weight, weapon/armor/resource/mount
status, provisional flag, capacity values, ship properties, mages study, skill limits,
full text, resources, and production skill/help maps), the static pluralizeName method
covering simple nouns, words ending in f→ves, man→men, and compound words,
and edge cases including negative weights and capacities, empty names, and special
characters. Cases verify that identifier tokens cannot be modified after construction,
that all capacity values default to zero, and that resource/skill maps are independent
and empty by default. All cases are independently reported and tagged `[Item]`.

`Data/ItemRepositoryTests.cpp` tests the real repository with real item storage,
covering insertion with all parameter combinations including automatic token uppercasing,
duplicate rejection by token, indexed access and insertion order, lookup by identifier
token with case-insensitivity, lookup by item name, token resolution matching exact
tokens and names, removal by token with size verification, clearing, persistence of
mutable properties through lookup, weight calculation from item counts with support
for missing items and negative weights, and man-item counting for unit capacity
calculations. Cases verify that tokens are stored and matched case-insensitively
(tokens are normalized to uppercase on insertion), that duplicate tokens are rejected
without size changes, that resolution uses stored plural-name matches, and that
weight/count calculations correctly ignore missing items. All cases are independently
reported and tagged `[ItemRepository]`.

GIVE simulation and warning checks share the parser in OrderParsingUtils.
The accepted GIVE shapes are:

```text
GIVE unit quantity item
GIVE unit ALL item
GIVE unit ALL item EXCEPT quantity
GIVE unit ALL item-class
GIVE unit UNIT
```

An optional leading `@` marks a repeating order; it is preserved in the order
text, not interpreted as a comment. Unquoted inline `@` is rejected. Semicolons
still introduce comments. EXCEPT-first and item-before-quantity GIVE forms are
rejected in both simulation and outgoing-transfer previews.
`GIVE unit UNIT` is recognized but ownership transfer is
not simulated. Item-class operands are accepted syntactically; class-transfer
simulation remains a separate task.

GIVE warnings identify a missing item after a quantity or ALL, including NEW
targets and repeating orders; `GIVE unit UNIT` remains valid without an item.
Transfers of men to a mage (exactly one LEAD and a learned magic skill), and
transfers of non-LEAD men to a unit containing LEAD, produce recipient-specific
warnings. Checks include NEW recipients, ALL/EXCEPT quantities, and prior
transfers to the recipient. Zero transfers and self-transfers do not trigger
these recipient warnings. Recipient warnings do not change transfer previews
or the existing inventory-accounting behavior. These scenarios use mocked collaborators in
`Function/OrderWarningServiceTests.cpp`; missing-item diagnostics are covered in
`Function/OrderParsingUtilsTests.cpp`. The NEW-unit faction getter is virtual
so mocks need not query the production singleton.
GIVE scenarios expecting no warnings include a WORK order to satisfy the
independent month-long-order requirement.
The warning fixture supplies one peasant by default; scenarios needing an
empty or men-less inventory set it explicitly.

All main-faction units, including NEW units, warn `unit has items but no men`
when their full projected post-command inventory contains positive item
quantities but no men. This uses the shared command simulation, including
BUY recruitment and silver received through GIVE/TAKE, rather than only the
transfer-checking snapshot or cached after-orders values. No transfer order
is required. Completely empty inventories and zero-count entries do not trigger
this warning; incoming or recruited men can resolve it. A BUY order that cannot
obtain any men does not exempt a unit whose projected inventory still has
positive items but no men. Regression scenarios cover funded NEW-unit recruitment,
BUY ALL, unavailable recruits, and recruitment into existing units with mocked
repositories. Warning checks do not change reported inventories.

TAKE requires `FROM` and accepts only:

```text
TAKE FROM unit quantity item
TAKE FROM unit ALL item
TAKE FROM unit ALL item EXCEPT quantity
TAKE FROM unit ALL item-class
```

TRANSPORT accepts only these transfer shapes:

```text
TRANSPORT unit quantity item
TRANSPORT unit ALL item
TRANSPORT unit ALL item EXCEPT amount
```

Its existing DISTRIBUTE alias uses the same grammar. Simulation, warning checks,
and transport item highlighting share the transport parser in OrderParsingUtils.
Explicit quantities must be positive; EXCEPT reserves may be zero but not negative.
Missing or extra operands and reversed quantity/item ordering are rejected.
Both parsers retain support for NEW unit references and leading repeat markers.

`Function/OrderParsingUtilsTests.cpp` tests the shared grammar directly,
including parsed payloads for valid orders and explicit rejection of invalid
forms. These atomic cases are tagged `[OrderParsingUtils]`, separately from
the Commands tests that check simulation and preview effects.
In both test files, TRANSPORT/DISTRIBUTE scenarios form one contiguous group.
Each scenario has two independently named cases with identical setup and
assertions: TRANSPORT first, immediately followed by DISTRIBUTE.

`Function/MonthUtilsTests.cpp` covers all three MonthUtils functions: every
month's name and number, invalid numeric boundaries, fallback behavior,
case/whitespace handling, rejected inputs, and unchanged output on failure.
Each scenario is an independently reported case tagged `[MonthUtils]`.

`Function/OrderChecksUtilsTests.cpp` covers order-check callback sequencing,
selected-unit refresh behavior, and previous/next warning navigation across
regular and NEW units. Navigation preserves the unit type and full (x,y,z)
target instead of resolving a bare number back to whichever unit matches.
NEW numbers can coincide with regular units or repeat across regions and levels;
each distinct unit is visited once, regardless of its warning count. Both map
UIs resolve that exact target before selecting its row and centering the map,
so NEW warnings do not redirect to unrelated regular units or another NEW unit's
location. Regressions use mocked units and repositories and include same-number
collisions, region/level disambiguation, navigation wraparound, and empty warning lists.
Cases are tagged `[OrderChecksUtils]`.

`Function/OrderItemTokenUtilsTests.cpp` covers item token resolution,
unit-reference consumption, and item tokens collected from supported orders.
Cases use mock repositories and are tagged `[OrderItemTokenUtils]`.

`Function/LocalEngineUtilsTests.cpp` covers local-engine settings persistence
and order copying and run preparation/finalization through an in-memory mock of
`LocalEngineFileOperations::IFileOperations`, including report selection,
turn updates, and write failures.

`Function/MainFactionExportUtilsTests.cpp` covers export-context validation,
next-period calculation, error messages, and suggested filename month padding.
Cases are tagged `[MainFactionExportUtils]`.

`Function/RegionDetailsUtilsTests.cpp` covers region summary text and the
resource, for-sale, and wanted rows, including after-order values and fallbacks.
Cases are tagged `[RegionDetailsUtils]`.

`Function/SkillFormattingUtilsTests.cpp` covers skill and prerequisite
formatting, prerequisite parsing, and skill-description content using a mock
skill repository. Cases are tagged `[SkillFormattingUtils]`.

`Function/StartupAutoLoadUtilsTests.cpp` covers configured data-file loading,
report-folder filtering and failures, and report-folder error-message limits.
It uses mock filesystem operations and a mock report repository; cases are
tagged `[StartupAutoLoadUtils]`.

`Function/StringUtilsTests.cpp` covers string normalization, splitting and
joining, numeric and RGB parsing, line-ending conversion, map serialization,
and faction-label formatting. Cases are tagged `[StringUtils]`.

`Function/TabRefreshUtilsTests.cpp` verifies the shared tab-refresh callback
order, final callback placement, and skipping of unset callbacks. Cases are
tagged `[TabRefreshUtils]`.

`Function/TradeTaxUtilsTests.cpp` covers tax-row calculation and severity,
current-period and faction filtering, produced-resource resolution, and FORM
orders for new units. Tax Report text covers guarding factions, people with
TAX orders, and regular/NEW unit numbers. Structured report rows provide men,
unit number/name, faction number/name, and coordinate-aware navigation targets.
The summary stays separate from the unit table; double-clicking a row closes the
popup before selecting the corresponding map unit in both UIs. Popup columns
fit their headers and contents; the window fits the column widths up to the
screen's available width and initially has a height of 264 pixels. Oversized
tables retain horizontal scrolling. Regional taxes display without a currency
suffix; the configured tax-per-man amount is shown separately. Additional taxers
needed are the rounded-up maximum minus current taxers, clamped to zero; a
remaining requirement of 0.1 person displays as 1. Configured tax rates
determine maximum and potential taxers and tax-row severity. Repository collaborators are mocked; cases are tagged
`[TradeTaxUtils]`.

Trade/Tax's Trades subtab matches reported For sale items against reported Wanted
items across all known settlements, including settlements last seen in older
reports. Both UIs show nine columns: item token, for-sale settlement name and
coordinates, for-sale amount and unit price, wanted settlement name and
coordinates, and wanted amount and unit price. Every matching seller/buyer pair
is listed, regardless of profit, sorted by item and settlement coordinates.
Pending BUY/SELL orders do not change these reported amounts. Double-clicking
either settlement's columns opens its region on the map; the item column opens
the for-sale region.

`[Trades]` cases in `Function/TradeTaxUtilsTests.cpp` cover matching item tokens,
complete market details, all seller/buyer combinations, unmatched items, reported
versus after-orders markets, older reports, unprofitable matches, and excluding
non-settlement markets.

Trade/Tax also provides a Maintenance mode with four columns: coordinates,
maintenance needed, available silver, and silver change. Silver change is
available post-command silver minus maintenance minus the region's currently
reported main-faction silver. Reported stock stays attributed to its original
region when units move; NEW units contribute only to the projected balance.
The change number is black for zero or growth, red for a decrease, without
changing other text or the row background. It groups current-period main-faction
units and NEW units by their projected end-of-movement (x,y,z), using
post-command inventories.
NEW units inherit affiliation from their origin unit. Silver is shared within
each region, not across coordinates or map levels; negative simulated silver
is retained. Empty post-command inventories stay empty rather than falling back
to report inventories. All occupied regions are listed, even if their totals
are zero. Backgrounds are green only when silver strictly exceeds maintenance;
exact balances and shortages are red.
MOVE, ADVANCE, and SAIL use the same rate, destination costs, road discounts,
capacity/crew checks, water restrictions, coastal entry/exit rules, flying
classification, and horizontal wrapping as the map arrows. Projection stops
at the last affordable, permitted step. For this overview only, missing region
information and unknown movement costs are estimated at cost 1 instead of
stopping at a gray arrow; known terrain restrictions still apply. The map
keeps its existing gray arrows and information warnings.
Units remaining aboard follow their fleet owner's sailing destination, including
NEW units and units boarding that fleet. Units leaving it are projected
independently. NEW units read their own FORM block rather than the origin's
movement orders. Men and silver both move to the projected region, where they
are pooled with residents; regions with no remaining units disappear from
the overview. No unit's reported coordinates or inventory are changed.
Both UI profiles use the same calculation and current configured ordinary/LEAD
maintenance rates. `[Maintenance]` tests cover pooling, rates, movement budgets,
roads, unknown-cost estimates, FORM isolation, passengers, boarding/leaving,
coastal and flying rules, wrapping, period/faction filtering, empty inventories,
negative balances, regional silver changes, and large totals with mocked collaborators.

Trade/Tax's Tax mode keeps its existing region list in the left half and shows
the selected region's shared tax summary and taxing-unit table in the right half.
Selecting another tax row updates the report; refreshing retains the selected
region if it remains listed. Double-clicking a taxing unit switches to Map and
focuses that unit, including region-local NEW units. Resources mode retains its
existing full-width view. These UI interactions require manual verification.

`Function/UnitCapacityUtilsTests.cpp` covers inventory-derived unit capacity,
ship fleet capacity, projected ship loading, and owner sailing contribution.
Repository collaborators are mocked; cases are tagged `[UnitCapacityUtils]`.

`Function/UnitSearchUtilsTests.cpp` covers unit-number parsing and search
statuses, plus regular/new-unit selection contexts and region lookup behavior.
Repository collaborators are mocked; cases are tagged `[UnitSearchUtils]`.

`Function/UnitsListSortUtilsTests.cpp` covers numeric-aware, case-insensitive
cell comparisons and empty-value placement in both sort directions. Cases are
tagged `[UnitsListSortUtils]`.

`GUI/UiProfilePolicyTests.cpp` covers automatic profile selection at display
size and DPI boundaries, including compact-profile precedence and explicit
profile overrides. It also checks the UI and map-hex scale tiers. Cases are
tagged `[UiProfilePolicy]`.

`GUI/MapLayoutPolicyTests.cpp` checks when the map may mirror right-edge
regions into left padding, including the single-column case. Cases are tagged
`[MapLayoutPolicy]`.

## Visual Studio versions

The script reads `cmake_build_generator.txt` from your user home directory,
not the workspace copy. Put the full CMake generator name on one line:

```text
Visual Studio 18 2026
```

`Visual Studio 17 2022` is also supported and remains the Windows fallback.
`--generator` overrides the file. The selected Visual Studio installation
must include its C++ build tools. VS 18 requires CMake 4.2 or newer.
Changing the generator automatically cleans the existing build directory,
because CMake cannot reuse a build tree from another generator.
Both application builds and CTest use the selected Debug/Release configuration.

The build-script unit tests use Python's standard library and mock configuration
file reads, filesystem operations, and build commands. Each test covers one
function behavior; they do not require Visual Studio or download dependencies:

```text
python -m unittest discover -s tests -p test_build_multi.py -v
```

## Catch2 expression decomposer limitations

Catch2's expression decomposer has known limitations that can cause compilation errors:

**Problematic patterns:**
- Array subscript operators in assertions: `CHECK(array[0].x == value)` or `CHECK(array[0].x < array[1].x)`
- Chained comparison operators: `CHECK(a < b < c)` 
- Complex boolean expressions: `CHECK(a.x != b.x || a.y != b.y)`
- Comparisons with complex indexing patterns

**Error message:**
```
error C2338: static_assert failed: 'chained comparisons are not supported inside assertions, 
wrap the expression inside parentheses, or decompose it'
```

**Workaround:**
Extract values into local variables before assertions:

```cpp
// WRONG - causes decomposer errors
TEST_CASE("example")
{
  const auto path = getPath();
  CHECK(path[0].x == 10);
  CHECK(path[0].x < path[1].x);
}

// CORRECT - decomposer handles simple comparisons
TEST_CASE("example")
{
  const auto path = getPath();
  const auto p0_x = path[0].x;
  const auto p0_y = path[0].y;
  const auto p1_x = path[1].x;
  CHECK(p0_x == 10);
  CHECK(p0_x < p1_x);  // Simple variable comparison is fine
}

// For boolean expressions, use logical variables
// WRONG
CHECK(endpoint.x != 0 || endpoint.y != 0);

// CORRECT
const bool notAtOrigin = endpoint.x != 0 || endpoint.y != 0;
CHECK(notAtOrigin);
```

**Prevention:**
- Avoid complex expressions with operators inside CHECK/REQUIRE macros
- Extract computed values or object members into local variables first
- Use simple, direct comparisons in assertions (variable to constant or variable to variable)
- When combining conditions with AND/OR, extract the boolean result into a named variable

This pattern was encountered in MapUtilsTests.cpp when testing hexagon polygon vertices and geometric comparisons.

