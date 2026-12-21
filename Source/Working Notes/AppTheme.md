# AppTheme

The author's side of the footnote of the same name.

## WindowShadow

The form restates its frame on every tick, and the painter bakes its tiles again on each tick the
color has moved.

## ThemeColors

The six shipped windowed apps build the starter theme from app-side source. CodeEditor requires
CodeBlock, so the starter includes that style. SeeDocs adds DoDont, Do and Dont.

Seeding a file read with the application default would let a palette alone pass the publisher
filter. Themes registers the starter as a document template and writes it when creating a file.
The editor compares a file with the template to detect edits. Its Differences view compares
the open document with the application default. The C++ tab and Export as C++ share one
generated module with an exported factory.

## Lightness

Contrast closing at 0.5 is the shape of the model rather than a fault in the mapping: a continuous
path from an elevation that rises with lightness to one that falls with it has to leave the maps
that are one to one, and 0.5 is where this family does. A crossing between two modes is a wash
through a flat mid-tone, and it is chosen knowing that.

## k_lightnessShareAtHalfElevation

2026-11-05. The elevation mapping needed more lightness in the middle while keeping both ends
fixed. Two shapes were tested at middle lifts of 0.06 and 0.12. The selected bend uses a fixed
lift of 0.12.

- The bend, `m e / (m e + (1 - m) (1 - e))`. Its inverse is the same form, so elevationOf stays
  one division and `constexpr`. The cost is the slope at the ends - steeper at the darker end,
  flatter at white - so the small offsets the built-in theme states near the page change.
- The bulge, `e + k (4 e (1 - e))^2`, kept a slope of 1 at both ends and so left those offsets as
  tuned, but had no closed-form inverse.

**Saturation had to leave the elevation crossing.** Saturation channels ran through `elevationOf`
and `lightnessOf` at dark lightness with no floor, where the straight axis made the crossing a
pass-through. A bent axis would have bent every saturation, so ColorRuleValue and BakedValue split
`applyTo` into `applyToSaturation` and `applyToLightness` over a shared `movedOnAxis`.

## ThemeColors darkModeFloor

`bake` puts the floor into each elevation channel - `BakedValue::lightnessFloor` - so nothing on
the paint path is told which axis it stands on, and `k_noFloor` is what every saturation states.

## BakedValue

Each operation standing at its identity is skipped, so a set at rest - where one operation holds the
whole weight - costs the one crossing a rule always did, and only a set being crossed pays for more
than one.

A Theme and a baked set are separate types because the file format and the editor stay as they
are: a Theme is what a person writes, a baked set is what a window is painted from.

## blend

The weighted mean of `setTarget` and `hue` is what holds the invariant that a set crossed with
itself answers that set. Applying the outgoing rule at one weight and the incoming rule at the
other does not hold it - two `Set 0.5` taken at 0.7 and 0.3 pull `1 - 0.3 * 0.7` of the way rather
than the whole of it.

## BakedColors pigmentHsl

The two tones an ink states are one color written once for each side of the theme rather than one
elevation the mode would orient. That pair has a real color half way, which the elevation axis
does not: the tones are chosen for each side rather than mirrored.

## MetricsSet

**Sizes joined the theme file on 2026-11-03**, for the SeeDocs article blocks: a block's look is a
theme fact, and the looks that differ by size come out of a set's sizes. Three choices were made
with it:

- Sizes are a list of their own beside the color elements. A control names its sizes and its
  colors apart, as it did, so the places that read a size stayed as they were.
- A switch reaches open windows through the set a control names and the sizes it stated. A
  control copying its set when built would have kept the old sizes until it was built again.
- A band width stands beside the border rather than a border weight per side, so the focus ring
  and everything reading the border stayed as they were.

**The maximum sizes stay out of the file.** Unbounded is the float's largest value, which reads
as a forty-digit number, and the check mark's is the only maximum a set states.

**A size worked out from a set and passed as a property stays as built** - tree rows, the
Settings page's captions and SeeDocs' fields, about 35 places. Each one follows a switch only by
stating its size again in themeMetricsChanged.

## Blocks

**The article blocks came in on 2026-11-03**: Callout, DoDont and CodeBlock - a themed block
holding a CodeBox that shows the code (Oj, 2026-11-04: "a child CodeBox on a themed block to show
its content"; a CodeBox wearing the block's element and set was the first build, and a code()
accessor the second, before "should be WithBody::body()"). The rule they keep is that a block's
shape is a control property - a SeeDocs project picks it - and its colors and sizes are the
theme's. A theme made for an export states the frames and bands; the built-in one gives tints
alone.

- The colors start from pigments through seedPigmentOf, which PaintEvent applies to any control
  wearing a seeded element. A rule could not name a pigment: a hue operation names a palette slot
  or a value.
- The marks - the message badges, the check and the cross - are drawn in pigment inks rather than
  the element's stroke, the way MessageBar's badge is.
- **The band is the edge indicator the framework already drew** (Oj, 2026-11-04, showing an open
  vertical tab, an open tab, a text box and a slider in edit mode: "these are examples of a band
  use"). Each control draws it at its own edge, in its own color, when its state says; the
  theme states the width per set, and TextBox and Slider gained sets for it. Drawing it for
  every control on the left in defaultPaintFrame was the first build, and could not hold once
  a tab's set stated one.
- **The band's color is the theme's** (Oj, 2026-11-04: "Band is new item beside surface and
  stroke, and Edit is a new input - virtual in control, not in StateFactors. Tab already has all
  inputs needed"). Band is a PaintChannel seeded like the stroke, and Edit a RuleInput read from
  Control::editFactor, which WithEditMode answers with its animated factor. The tab's and the
  edit mode's bands were drawn in indicatorRgb - the accent over SelectedText's resting surface -
  and the blocks' in their stroke. The built-in rules keep those colors: the Tab element reads
  Selected and Any Non-Window reads Edit, both in the accent's values, and the callouts' and the
  code block's stroke rules became their band rules. The tab's band ran from half opacity to full
  as the tab opened; its opacity is now the rule's level, from none to full, and its length still
  follows the open state.
- **MessageBar is a callout** (Oj, 2026-11-04, showing a notice card: "That is what Themes call a
  Callout"). It wears the Callout set and the element of its icon, one for each of the five
  icons, and its stripe became the set's band. The built-in callouts are that card: a surface
  near the tooltip's, tinted by the kind's pigment, and a 4 point band in it. A surface rule can
  not keep the tooltip's own hue - the band's color starts from the surface, so the kind's hue
  has to be there.
- Figure waits on a question about SVG: every figure in the manuals is SVG, and the framework
  decodes PNG alone.

## ElementRules

**The cascade came in on 2026-11-04**, after a round of decisions (Oj: "1 b; 2 shared base; 3;
4 a; 5 b", then "1 a; 2 a; 3 nothing; 4 separate list", then "1 a; 2 b; 3 a; 4 b; 5 a"):

- **Chains are additive.** A rule is a pipeline step, not a property, so a child's rules adjust
  what its base's left rather than replacing them; the same selector in a child and its base is
  two steps. Related sets got a shared base holding what they state alike - Any Button, Any
  Indicator, Any Callout, Do and Don't - rather than one deriving from the other, since a child
  cannot take a rule away by restating it. Dropping an inherited rule is its own list, so the
  editor can move a grayed inherited row there and restore it.
- **Resting rules first, then state rules, each base to element.** Pure base-first order would
  run Any Button's Hot before Button's resting surface, and Pressed is a Scale, so the two orders
  differ. The chosen order reproduces every color the four keyed lists produced, except where an
  element's own state rule meets a base's on one channel - a tab's or a tool button's stroke now
  adjusts the ring instead of being wiped by it.
- **Any Window is a base, not a position.** A root wearing nothing takes no rules and paints
  nothing, by design: other window kinds are coming (full-screen overlays with no surface of
  their own), and the gap is visible at once. Any Non-Window is no default either, which is why
  TextBox wears a Text Box set and why the element-less interactive controls were listed for a
  decision.
- **The list is open.** A theme states as many sets as it likes; an application names its own
  in AppParams and ships their built-in sets as a theme file's text, until the built-in themes
  are refactored. The Themes app's Testee and Bestee are the first application elements.
- **A theme file carries every set whole**, because the Dom answers a list whole. A user theme
  no longer takes a list it omits from the built-in, and a migration script wrote every set into
  the existing themes.
- **The two indicators' Selected values were a bug**; the shared Any Indicator took the accent's,
  which Hover Indicator had.
- The generator writes the sets in one `rules.elements = { ... }` statement for the built-in
  file, and `rules.add(...)` / `rules.remove(...)` statements for a theme pasted into an
  application. Write to source leaves the application's own sets out.

**The Themes app edits a set's chain on its page** (the second step, the same day, from mockups
Oj picked: "1 b; 2 a; 3 a; 4 b"). A page shows the set's own rows first, then one group per base
of the chain, the nearest first, each headed by the base's name and how many of its rules reach
the set; Delete on a base's row puts the rule's selector into the set's dropped list, and the row
stays in its group struck through, with a Restore link. A rule a set between dropped is struck
too, named, with no link. The editor filtered the base and background lists to avoid cycles.
The background picker omits any style whose `backgroundChain` already contains the style
under edit. The chain also stops before a repeated style in a loaded theme.

The sets no row of the framework's shows stand under one Own sets
category, listed again from the theme after every change: a set the theme names is a row and a
page there, Add set on the category's page makes one over Any Non-Window and opens its row for
the name, and Delete set is the last tool on such a page.

The inherited rows are text rows written through the writers the editors use (Themes_App.RuleText,
which the editors' faces read as well), struck by the row's own paintCell over the measured lines.
A rule restored, a set added, renamed or deleted and the rows a move left out of order are
settled on a tick: the click or the in-place editor that asked stands on rows that go.

## ControlStyle

**Sizes joined the color rules on 2026-11-06.** Oj: "The reason why they were separated in the
first place was to have one place when you can state a shared metrics for example for a secondary
window. But with color rules cascading now that reason is not valid anymore. To say more, lack of
metrics cascading is causing some copy-pasting there." The decisions (Oj: "1. a; Page's sizes were
a nearest set. Combobox dropdowns, scroll bars are getting their own styles. 2. good; 3. a; 4. a;
5. One page per set, and the set name is ControlStyle"):

- **One chain for both.** A style's `metrics` is a `StatedMetrics` of optional fields, and
  `resolvedMetrics` walks the chain root first with each stated size replacing the one below.
  Rules add up along the chain and sizes override, because a size is a value and a rule is a step.
- **A control wears one style**, through `ElementIndex`, and takes its rules in paint and its sizes
  in layout. Where a control had named a color element and a metrics set that did not pair, it got
  a style of its own: Dropdown over Any Window with Section's surface rule, Expander and Field over
  Section with the frame sizes a page carried, Scroll Bar, List Item, Grid Cell, Slider. Field is
  the one style beyond Oj's list: the Themes app's framed facts wore Section with sizes of their
  own.
- **Where a pairing was not real, the sizes are stated.** The tool roots wear Tool Bar or Section
  and state Dialog's radius and shadow as properties; the in-place editor's body states Menu's
  sizes. An expander outside its Section mode wears nothing, as before, and so takes no inset.
- **The shadow is a size.** `WindowShadow` moved into `ControlMetrics`, so a style states a
  window's blur, offset, spread and opacity beside its other sizes, and `FormControlBase` reads
  them from the content's block.
- **A theme file writes only the sizes a style states**; a size omitted is inherited. The
  generic `ScalarSerializer<std::optional<T>>` writes none as an empty value.
- **The chain gave every old set a home.** Any Button carries the button sizes, Any Indicator
  the mark's, Any Callout and Do and Don't theirs; Dialog restates its radius and shadow over Any
  Window's; Grid carries the frame every grid had. A harness checked every element's resolved
  block against the old sets before the sets went.
- **The Themes app shows a style's sizes under its rules**, one grid per page, with the stating
  style in a From column and a muted value for an inherited size; Clear puts a size back to its
  base's. `ThemeMetrics` holds the shared border weights and the default tooltip padding.

`StyleMetrics` is resolved once per theme switch, one block per entry in the application table.
`ControlIndices` caches the shared indices used in paint and layout. Controls resolve other
identifiers when bound. `AppContext::applyResolvedTheme` raises `StyleMetricsSwitchEvent` only when the
resolved sizes change. `RichControl::styleMetricsChanged` applies the new sizes and keeps
each size the control stated.
