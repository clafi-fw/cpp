# Application

The author's side of the footnote of the same name.

## Application elements

Both builds read `Source/Bricks.cmake`. A target names its roots in `<target>.bricks.txt` beside
the project. An absent file selects the common units alone unless diagnostics are enabled.
A brick lists its sources, dependencies, and the elements it provides and requires. The resolver
visits dependencies first. It rejects cycles, unknown bricks and overlapping source ownership.

MSBuild runs the script before assigning project configurations and scanning modules.
CMake runs it at configure time. Both compile `Application.Bricks.cpp` once for the target.
Its generated include holds the declarations from the same traversal that selected the sources.
The window application calls `applicationElements` directly so the linker must resolve the
selected declarations.

Application declarations come first. The resolver visits the selected bricks and the common
control groups in dependency order. A console target lists `Console` to omit the common groups
and automatic diagnostic window. ElementTable checks requirements after registering every owner.
The public identifier is a token. Each table assigns its own indices.

Article owns the DoDont control and provides Do and Dont. Article and CodeView both depend
on CodeBlockStyle, so SeeDocs can require CodeBlock without linking the source viewer.

The Information page lists the names from the running application's element table on one
comma-separated line. In Themes, Paste appends new names to the Required elements list.
The checkboxes show the StackView selection. The editor saves all names in the list, in order,
as the Properties/RequiredElements array.
It creates missing styles at the root and keeps each existing style's base. The editor looks up
metrics in its own element table. It uses standard metrics and a local preview binding for
styles outside that table.

## Static libraries

ClaFi owns the common modules. Each `LIBRARY` brick builds a static library named ClaFi followed
by the brick name. A library can depend on other libraries. The application links all selected
libraries and compiles the remaining units alongside `Application.Bricks.cpp`. Each application
has its own element order even when the library files are identical.

- Syntax includes the lexer and language definitions. The Pascal definitions use the indentation
  rules. CodeView adds the source viewer and CodeBlock. CodeEditor adds editing commands.
  HexView reads bytes independently.
- Browser supplies navigation. DocumentPages adds the document browser, pages and path utilities.
  The theme picker uses Folder and List from the common library. SeeDocsCli uses TextFile.
- PathArt supplies the scenes, themes, sprites and effects. PathArtControls adds SceneOptions.
  MillScene and MillSceneCli share the scene library. Only the window builds SceneOptions.

MSBuild keeps the source entries in `ClaFi.vcxitems` visible in the IDE. Before module scanning,
`ClaFi.vcxproj` removes the files in the resolver's `Excluded.txt` from its compile list. This
project also compiles the standard library modules. The resolver supplies `Sources.txt` and
`Libraries.txt` to each brick library and application. The latter file supplies project references.
Library references give the compiler access to modules. Each archive holds only its own objects.
The solution's project dependencies tell the IDE which libraries to schedule first.

`ClaFi.Build.props` separates outputs by toolset, SDK, platform, configuration, diagnostics and
whole program optimization. A global `OutDir` or `IntDir` controls the application. Each library sets
those properties locally so its objects and module files stay together across application builds.

CMake uses a binary subdirectory for each library configuration. Ninja builds the consumer
module files on first import. A second target may import additional modules from the common
library. WhatsClip compiles its pages in WhatsClip_Lib. The `MODULE_LIBRARY` argument makes
the selected libraries available to those pages and to the executable that imports them.

With the platform set to `none`, build `ClaFiSelection` to compile all the bricks and the
application table. With diagnostics enabled, this target also compiles the diagnostic window.
Platform-free executables skip the window because its initializers depend on platform services.

The platform-free SeeDocsCli build reaches FormContext through the module initializers for
TextEngine.Types and DrawIconEvent. The scanner uses no windows. The linker discards unused
sections so these objects can share an archive with the scanner's dependencies.

## watchDirectory

A folder can start watching its directory only after the directory exists. On a fresh
installation, New theme and Save As both call `createDirectoryIfMissing` before writing.
The call starts the watch if it creates the directory.

If another process creates the directory, the folder receives no notification. Until the
watch starts, each request for the file list checks for the directory. Once it exists,
the folder starts the watch and reads the list again.

## Application

The type travels no further than this constructor: what reaches the context is
`gpuBackendFactory<GpuBackend>()`, a plain function pointer, null where no backend was named.

**The platform stands first and falls last.** Application<Platform, GpuBackend> holds the platform
in PlatformHolder, a base ahead of ApplicationBase, rather than as a member behind it: bases
are built in declaration order and destroyed in reverse, so the platform is built before the
context and the themes manager and destroyed after them. Everything the application owns -
its config, its windows, the themes watcher and its thread - is built on a standing platform
and goes down on one, and a UiTimer stopped by a dying member finds the timer manager still
up. Nothing that owns a UiTimer outlives the platform - the animation controller is
AppContext's - so a timer hook finding no manager standing is a broken order and says so.

## AppDefaults

**A config's defaults are the framework's nodes with the answers the application states.** AppDefaults
carries those answers into the schema the context builds, so the nodes the config holds start on
them; an answer the application leaves unstated keeps the framework's own - Auto, GPU, and the whole
window on the render scale. The render scale default is normalized while the context is built, as a
stored share is: a value the row does not offer is brought to the nearest one and written back.

**MillScene opens on the CPU at half the pixels, in the dark**, so the showcase starts on the
backend that draws its scenes and on the side of the theme its settings are about. The answers are
stated in `millSceneApplicationProperties()`.

## configSharePath

**The nesting is what keeps a shared folder out of the applications' reach.** An application's
own folder is named after the application, one level under the publisher, so a shared folder
at that same level answers to any application called after it. An application named Themes
would write its `Settings.ini` and its open tabs into the themes directory, and clearing Keep
settings on this PC would take every user theme on the machine with it - deleteConfigFolder
removes the folder and everything under it. Under `Share` no application name reaches one.

## AppMenu

The Windows brick compiles `Application.WindowBricks.cpp` once per window application on both
platforms. The resolver writes `ClaFi.WindowBricks.h` from the full dependency list. This keeps
the selection out of the shared WindowApplication module and its compiled interface.

AppMenu builds AppButton, the popup, Settings, Information and the theme picker in ClaFiAppMenu.
Browser needs the button. DocumentPages also calls `allowSettingsStorage` from Settings.
Without AppMenu the window contributes an empty anonymous config section. Application links
go straight to the handler in ApplicationProperties. With AppMenu, the menu handles Settings
links and forwards the remaining links to that handler.

**A command runs in the click that chose it**, inside the menu's loop. The menu's Form is a local of
openAppMenu, so it outlives the click whatever the handler closes. Exit closes the menu before it
asks the root form to close, so no popup stands on a window that has gone.

**The menu keeps the window it was placed in** - AutoFit::No, the form's default. A window placed
again around its pages would move under the pointer, a section opened or closed on the Settings
page taking the edge the pointer stands on somewhere else. The floor - k_height, the Settings page
with every section open - holds the pages instead, so the placement never cuts the menu below that.

**A rule stands above the framework's pages.** The FlexSpacer takes the room above it, so the rule
is what marks where the application's entries end and the framework's begin, and the room above it
reads as that boundary rather than as a gap with nothing to say.

## OptionsPage

Every section states `VerticalAlign::Top`, for the reason ThemesList states it: a wrapping panel
deeper in measures one lane and wraps into as many as it needs once the width arrives, and every
group between it and the page has to be free to follow.

## SettingsPage

**A panel rather than a page of its own**, because two things stand here and only one of them
scrolls. The body is a ScrollBox over an OptionsPage - every section on one column - and the
bottom bar is the foot. A column could not have done it: a stack hands its items the heights
they measured and keeps nothing back, only a filling item takes what a lane has over (see
Control::fillsLane), so a box standing in one is never given the room that is left nor cut to
it. PanelBase's slots are the arrangement for a flexible middle between bars that hold still.

**Every row reads as one line**, a caption and the options it names side by side. The captions
stand in one box wide enough for the longest of them, so the options start at one left edge down
the page. GraphicsSettings uses this layout for the backend and render scale in both Settings
and the scene menu. The selected tool button in each row is highlighted.

**Render scale shows the scale used by the active backend.** The GPU draws at 100 percent.
Its disabled row keeps the CPU scale in the configuration for the next switch back to the CPU.

**The slot is stated, not filled.** A lane hands every item the width it measured and only a
FlexSpacer takes what is over - see Control::fillsLane - so the slider carries a width of its own,
stated to leave the row about as wide as the themes above it are capped at. **The percent follows
the slot**, in a box wide enough for the widest of them: the slot starts on the same edge the theme
picker does, and the number gaining a digit moves nothing to the left of it.

**The slots carry no stepping buttons.** A percent is stepped by an arrow key, and an end button on
a slot that resizes the form it sits in walks out from under the pointer holding it.

## ScaleSlider

**A slot that answers to its own position is a loop.** The position is read off where the pointer
stands in the slot - see SliderBase::Thumb::nestedDrag - so a slot free to grow and move with the value
it is naming does not settle under a pointer. A slot half as long makes a pixel of travel worth
twice the percent, and the slot's own left edge travels further than the pointer does, which
reverses the sign. What it does instead of following the pointer is swing between the two ends.

**The hold is taken at the press, in two places.** A press on the thumb stops propagating before the
slot sees it - see SliderBase::Thumb::nestedPressDown - so thumbPressDown is the hook that covers that
one, and nestedPressDown covers a press on the slot. Both are taken before the base runs, since the
base sends the position to the point under the pointer and raises the change that writes the
config. The release needs one place: an up walks the whole chain, so a thumb, a slot and an end
button all reach nestedPressUp here.

A press on an end button stops propagating as well, so it never reaches the hold; its release does
reach followScale, which has nothing to let go of and does nothing.

## InformationPage

The page holds its connection to the check's event in a ScopedEventConnection, which drops with the
page.

**The description contributes at most 400 design units to the menu's initial width.** The backstage
measures all its pages - see PageSizing::AllPages. Once the page has a width, the description
fills the same column as the title and update rows. Each paragraph wraps at that column's width.

The name and version share a paragraph and a baseline. The check button and automatic check box
have the same minimum width, which keeps their column in place when the button reads Try again.

## ThemesList

**The view alone, with no box around it.** A box here would be a second bar inside the page's
first, kept short by a stated height that cuts the tiles off.

`ItemSizing::Equal` is what keeps a lane's surplus from piling up at the right: the row is cut into
equal shares and each tile stands in the middle of its own, at the size it always had - a
DocumentTile takes the share of the lane it is handed, and the share is a box rather than a size.
## ThemeTile

ThemesList owns the parsed themes and clears its tiles before releasing them. The selected
storage reads the files, including defaults for fields omitted from legacy files.

## connectAppPage

An application's pages join the strip the menu already has rather than a second tab control inside
Settings: one click reaches any of them, the application is named where the eye goes first, and a
page is free to be a list where the Settings page is a column of small answers.

## ElementDescriptor

The descriptor supplies a style token and the rule for its sizes. The application table keeps
both at the same index. Theme files keep the full list of styles, including tokens absent from
the table. The palette fields Accent and Spot have their own serializers.

BakedRules and StyleMetrics keep the address of the table that set their order. AppContext
owns the table before the first theme and checks both addresses when it takes a theme.
Equal lengths alone would allow a transition to blend two different elements.

## ThemesManager

WindowApplicationBase builds the manager after AppContext and destroys it first. The manager owns
the connections to the theme path, color mode, and desktop mode. Their destruction disconnects
them while both the config and the platform event source still stand.

The table resolves each provided or required style once. The registration keeps the declaring
owner and each group that needs the style. An application can require GridRow before Grids
declares it. A default theme missing GridRow then names both groups in the error.

The manager checks the default against the context's table before connecting events.
The publisher filter uses the same lookup. Every bypasses that filter without changing the
requirements used for startup or the Information page. The picker and the saved path both
use offersTheme so a filtered file cannot be selected by restoring its path.

WindowApplicationBase::initialize applies the initial theme before loading config. The path and
mode changes during the load use the same handlers as changes from Settings. The first window
opens with the resolved theme in place. AppContext takes the baked colors and metrics and runs
transitions once windows are listening.
