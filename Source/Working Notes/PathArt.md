# PathArt

The author's side of the footnote of the same name.

## Scene

Scene was cut out of MillScene when the showcase gained more pictures than the mill: MillScene
derives from it, named Mill, and the seven others come from createScenes(). The showcase holds the
mill as a member, since its theme picker drives it, and the others in a list after it.

The theme picker belongs to the mill alone and stands on the mill's page of options; a
hover preview over the Scene group shows the scene under the pointer and puts the picked one back
when the pointer leaves. The config keeps the scene by name in `Scene` and the theme in
`SceneTheme`, so a scene added or moved in the list does not shift what was stored.

The list runs Chase, Bot Talent, Ghost, Clockwork, Comet, Earth, Orrery: the Chase and the Orrery
changed places (Oj, 2026-11-10, "Swap Orrery and Chase"), and the Chase went to the head (Oj,
2026-11-14, "Put the Chase before the Bot Talent"). createSceneViewsSchema follows the list, the
Chase's view first and the Earth's before the Orrery's.

The theme list runs from Clear Day through the day themes to the night ones, Calm Night last
(Oj, 2026-11-10, "Reverse the scenes theme list, make the Fresh Spring default"; Fresh Spring was
renamed Clear Day on 2026-11-11). Clear Day is the default by being first: ThemeBlend and the
showcase both start at index 0. A stored pick is found by name, so it still opens in the theme it
names.

**Scenes, sprites and effects stand in three folders** (Oj, 2026-11-07, "Make folders for scenes,
effects, sprites"). A sprite is a figure with a pose of its own - a struct of where it stands and
how far into its motions it is - drawn by one free function; an effect is a field or an overlay -
stars, rain, fog, steam - drawn the same way from a struct of what it covers. What is drawn once,
in one scene, stays in its scene: the stage, the graveyard, the plate, the lake, the globe, the
landscapes. Module names keep the kind as a suffix and leave the folder out, as Icons does:
`ClaFi.PathArt.WolfSprite` in `Sprites/WolfSprite.cppm`.

**A sprite keeps its colors in a palette of its own**, except the mill's: the mill's figures and
weather take their colors from the theme, passed in as a struct beside the pose, since the theme
crossfades them. Three scenes whose palette would share a sprite's name took a `Scene` in theirs -
`GhostSceneColors`, `CometSceneColors`, `EarthSceneColors`.

**A sprite's idle motions run on a time the scene hands it** - blinks, twitches, flickers, each a
whole number of times per unit of that time - so it loops in any scene that hands it a whole
number of units a cycle. The satellite takes two: `orbitTime` turns its panels once a round, and
`blinkTime` is the cycle time times `k_lively`.

The split was checked against renders taken before it: the seven scenes at 800 x 600 and 500 x
700, eight times each, and the mill in every theme at four times. Nothing moved by more than two
levels of a color channel, except the pendulum in ClockworkScene - seven levels along its edge,
where its swing's sum now comes out in another order.

**Each scene states its own cycle.** All of them run at 40 seconds except OrreryScene and
EarthScene, which run at 240: the first mockups ran both at 40, and the planets and the turning
Earth were far too quick. Slowing the whole cycle slowed the twinkling and blinking with it, so
those two multiply their quick details by `k_lively`, 6, to keep the 40-second pace. Changing a
scene's speed is its `k_cycle` alone - every motion is counted per cycle, so a new length changes
the pace and never the loop.

**SceneTime carries the cycles passed** (Oj, 2026-11-08). Fitted into a cycle, the Satellite's orbit
showed every region only at 4 orbits and 3 turns of the Earth in 12 minutes, and Oj: "you have an
infinite surface - the orbit does not have to repeat itself". A motion that never comes round needs
time past the cycle, which a frame depending on cycleTime alone cannot hold. Of three ways -
SceneTime in draw, a setter on Scene beside the look, the scene counting the wraps itself as the
mockup did - Oj picked SceneTime in draw. A scene counting the wraps itself would make a frame
depend on the frames before it, so a still or a jump would start the orbit within the first cycle.
The showcase counts the wraps as it brings the cycle time back into 0 to 1. The other scenes' frames
came out bit for bit the same, in both looks.

**A scene moves its own view** (Oj, 2026-11-08, "Drag & Scroll (the globe)"). Asked how the drag and
the wheel should reach a scene - virtuals on Scene with the scene keeping its view, the view passed
into draw beside SceneTime, or the showcase talking to the Satellite alone - Oj picked the virtuals.
Passed into draw, the view would be summed pixels and notches the scene turns into angles each
frame, so a drag made at one altitude would mean another after a zoom; kept by the scene, each drag
is turned into angles at the altitude it is made at. The glide and the easing of the wheel stay with
the host, so the scene keeps no clock: ScenePanel runs both on the time between frames, which a
paused scene still has.

**A press tells the scene it holds the view** (Oj, 2026-11-09, "you press and hold, you zooming in
and out, you dragging - means that you are in control now and the globe should not move for a
while"). A press held still reached the scene as nothing, so the scene could not tell it was held.
Of a virtual on Scene - holdView(bool), the scene holding what it chooses - and the host freezing
the scene's time, which would have stopped the satellite's lights and the stars' twinkle with the
globe, Oj picked the virtual. Its parameter is unnamed in Scene, as dragView's and scrollView's are,
for the empty body's sake; EarthScene names it `held`. ScenePanel calls it on a press and its
let-go, and lets go of a scene shown away from while held.

**A scene keeps its view in a config section of its own** (Oj, 2026-11-09, "Remember zoom, position
and orbit"). Of one line of named values passed as text, a config section the scene reads and
writes, and a struct of numbers on Scene, Oj picked the section. The config is read with its schema
as the application is built, before the form makes any scene, so a virtual viewSchema() had no
scene to ask; of a static per scene gathered by createSceneViewsSchema(), the scenes made before
the application and handed to it, and a throwaway scene list (start-up waiting about 15 ms for the
Earth's coastlines as it went), Oj picked the static. storeView and restoreView are virtuals; the
showcase restores in its constructor and stores on the form's close, as BrowserControl does.

**A scene states its own choices** (Oj, 2026-11-09, "Add a direction selector to the options"; the
Earth's turn, labeled Eastward and Westward). Of choices on Scene kept by the scene in its view's
section, the same choices kept by the showcase under a section of its own, and a turn property on
EarthScene alone that the showcase would name, Oj picked the first. SceneChoice is a name and a span
of option names; the host builds a picker per choice the way it builds the look's, previews an
option on hover and puts the pick back, and never stores it: the scene writes it in storeView.

**The let-go is a call of its own** (Oj, 2026-11-09, "The decision is made when the user releases
the mouse button"). The scene needs the pointer's speed at the release, which only the host knows.
Of letGoView(speed, bounds) in place of holdView(false), and holdView taking the speed beside the
flag, Oj picked letGoView; holdView now only ever says true. ScenePanel hands over the speed its
glide starts at, 0 below the glide's 2 pixels a second, and lets go of a scene it shows away from
at 0.

**A drag takes hold of the view, and only from the globe** (Oj, 2026-11-09, "you can press
anywhere and the rotation stops. And you may want press anywhere just to close a popup menu"). The
press held the view and a still let-go hung the satellite, so every click did: one on the readings,
which the panel's nested handlers caught, and the one that closes the backstage, which
FormBase::wnd_mouseDown hands on to the control under the pointer once the popup is down. Read off
the code and not seen: a single pixel of jitter in a click's last 80 ms made at least 12 pixels a
second, a fling that re-aimed the orbit. Of the view taken once a drag leaves the click's slack,
the same with a long press to hang, a press holding at once and giving the flight back on a click,
and the framework keeping the press that closes a popup, Oj picked the first, adding "only presses
on the ball itself should count, and the cursor should be set to handpoint while over the ball".

- Scene::dragMovesViewFrom, a virtual answering offersView() by default; EarthScene answers for
  the disc globeDiscAt places, the same one heldPointAt reads.
- ScenePanel keeps a press only when it lands on the panel itself, not a control over it, and
  where the scene says a drag moves the view. The slack is DragEvent::pastThreshold, 16 unscaled
  pixels; the drag then starts from the press point, so the first step carries the whole slack and
  is dated at the press - dated at the move, a slow drag past the slack let go at once would read
  as a fling of up to 1920 pixels a second at 100%.
- The hand comes from mouseMove asking the scene, so a wheel zoom under a still pointer leaves the
  shape as it was until the pointer moves.

**The wheel leaves the flight alone** (Oj, 2026-11-09, "also the wheel should not anymore stop the
fly - and that is the last code that uses the 5-seconds resume timer"). The wheel was the one touch
left that held the globe for k_heldStill and eased it back over k_easeBack, a let-go having reset
both. They went with it, as did stillTimeBy, m_viewTouched and m_lastTouchAt: stillSecondsAt counts
only the frames drawn while a drag holds the view, so every frame away from a drag is bit for bit
what it was.

**A press on the globe holds it at once** (Oj, 2026-11-09, "with a handpoint indication and limited
click area, click may stop without a threshhold"). The slack went, and ViewPress with it: a press
where the scene says a drag moves the view holds the view as it comes down, and a still let-go hangs
the satellite, a click included. The jitter fling read off the code - one pixel in a click's last
80 ms reading as at least 12 pixels a second - applies again to a click on the globe; named to Oj,
not guarded.

**A still click toggles the flight** (Oj, 2026-11-09, "make a still click to toggle the movement").
Of clickView() on Scene, a clicked flag on letGoView, and the host toggling through a query on the
scene and a resumeView(), Oj picked clickView. Its default lets go still, so a scene that offers a
view and takes no clicks goes on as it was. Still is the framework's click slack,
DragEvent::pastThreshold: a press let go before any drag event past it is a click whatever its last
moves read, which also answers the jitter fling above. EarthScene's let-go is split into
hangSatellite and flySatelliteOn(trackAngle); a click flies a hanging satellite on at the track
angle kept from before it hung, laid on the picture as it stands exactly as a fling lays its own.

**A double click is the scene's too** (Oj, 2026-11-09, "double click to advance day/night cycle").
Of doubleClickView() beside clickView and an advanceDay() named for what it does, which the host
would map the double click to, Oj picked doubleClickView. A double click's first click toggles the
flight, and its second press, let go still, toggles it back; of keeping that, a single click
waiting out the double-click time, and the first click's toggle standing, Oj kept it. ScenePanel
answers DoubleClickEvent on the panel itself and does not stop it, so FormBase::wnd_doubleClick
hands the second press on to wnd_mouseDown as it does for every control that leaves it.

**doubleClickView answers whether the scene took the double click** (Oj, 2026-11-11, "Double click
which a scene has not handled", for the showcase's fullscreen). The default answers false and the
Earth answers true. ScenePanel asks only where a drag moves the view, as before, and enters or
leaves fullscreen on a double click nothing took.

**The panel hears the double click as it bubbles** (Oj, 2026-11-11, "It fails to catch double
click under(and on) the readout"). ScenePanel::doubleClick was raised only for a double click on
the panel itself. One on the readout, the chart or the bar holding them has that control for
its receiver, there being no ClickTarget::Self above it. nestedDoubleClick passes through the
panel from all of them, and the scene is still asked only where the panel itself was clicked.

**The way out is in the scene's context menu** (Oj, 2026-11-11, "Exit full screen in context
menu"). The menu's one line is the form's Escape action, so the line carries the key. It is
raised from the scene panel's ContextPopupEvent, which a right click on the readout or the chart
bubbles through as well, and only while fullscreen.

The action's click names MillSceneForm's own form. Action::connectPresenter invokes with the
click's form, which for a menu line is the menu's, and a menu's window takes no fullscreen.

It was connected on the root first and narrowed to the scene panel. On the root it would also
answer the keyboard's menu key, whose walk starts from the focus - left on a title bar control
that is hidden while fullscreen - and whose menu drops from its owner's rect rather than from a
pointer. Under sway that key raised nothing at all: XKB_KEY_Menu arrives as a key down, and
nothing on Wayland turns it into wnd_contextMenu.

**The themes are in the scene's context menu as well** (Oj, 2026-11-11, "switching the scene
themes from the context menu"). Of a Theme line opening the themes in a list beside it and the 24
as lines of the menu itself, Oj picked the line. Asked whether the menu opens in a window too or
only in fullscreen, he picked both, so a window has a context menu now, holding the Theme line.

**The list is the page's theme picker** (Oj, 06:47, "ideally reuse the layout, preview is a must").
The first delivery listed the themes as 24 actions, one line each, with no preview: an action
hears no hover. Of the picker's lanes standing in the menu itself and standing beside the Theme
line, Oj kept the line, which took framework API: a group line whose list the caller builds
(Menu::addGroup with a MenuListBuilder), a control of the caller's standing in a menu
(Menu::addControl) and a way for it to close the menus behind it (Menu::closeOnCommand).

- **One builder for both pickers.** buildThemeLanes builds the lanes into a column and keeps them
  in a ThemePicker - one per themed scene's page of options, and m_menuThemePicker for the menu's.
  The preview, the return to the pick and the double click come with it; in the menu each button's
  click also closes the menus.
- **Running it showed three gaps in the framework**, each fixed where it was:
  - The Theme line, as an action with no click handler, was disabled - see the Action section of
    the Control-Foundation working note. The line is no longer an action, and the fix stands.
  - A selected command's line drew like the rest - see the MenuItem section of the Controls one.
    Unused here now, and kept on Oj's word.
  - About half the lists opened by a rest of the pointer froze the window until they closed, plain
    lines as well as the picker, which defeated the preview - see the TimerManager (Linux) section
    of the Platform working note.
- **Left in the lanes moves left**, and closes the list from the first lane: Menu::nestedKeyDown
  closed a list on Left before the navigator saw the key.

**The scenes are in the scene's context menu as well, and Full screen stands for Exit full screen**
(Oj, 2026-11-14, "Add to context menu: Toggle full screen (instead of exit), Scene selector (before
the theme)"). The Scene line comes first and opens the Scene page's tile lanes beside it, with the
preview, the return to the pick and the double click; in the menu each tile's click also closes the
menus, as the theme buttons' does. Its icon is the picked scene's own, drawn by Scene::drawIcon into
the line's icon rect.

- **One builder for both scene pickers.** buildSceneLanes builds the tiles into a column for the
  page (m_pageScenePicker) and the menu (m_menuScenePicker). ThemePicker became PickerLanes, held by
  the scene pickers and the theme pickers alike, and showThemePick became showPick, which moves
  either kind's current item from `previous` to `picked`.
- **Full screen is the F11 action**, whose state is selected while fullscreen and whose click
  names MillSceneForm's form, as Escape's does: from a menu line the click's form is the menu's.
  Escape keeps leaving fullscreen from the keyboard, and is on no menu.
- **Every scene has a context menu now**, in a window as well, the Scene line being on all of them.

**Exit is in the scene's context menu** (Oj, 2026-11-14, "Add an Exit application command to the
context menu"). It is the app menu's Exit - "Exit" and the application's name, beside the same
door - standing last, under a separator of its own. A fullscreen window has no close button, and
this is the way out the pointer reaches there. The click closes the menu and then asks
MillSceneForm's form to close, as closeApplication in AppMenu does with the root form: from a menu
line the click's form is the menu's. requestClose leaves the window up where readyToClose says no.

**Every scene draws its own icon** (Oj, 2026-11-09, "Make the scene buttons big tiles with top
icons, in rows"). Of a still of each scene, the scene's own sprite and eight new line pictograms,
mocked up from the scene code, Oj picked the sprite. drawIcon is a pure virtual on Scene rather
than a painter table in the showcase, because the colors a figure is drawn in - the Chase coats,
the clockwork's metals - belong to the scene.

- **Framing.** Each figure was posed in the mockup harness and its extent measured where alpha
  passes 10 of 255. The pose is written about the center of that extent, and SceneFrame::Spanning
  is given its longer side, so the figure fills the shorter side of any bounds. At 48 pixels most
  figures read as specks, so the showcase draws them in a 64-high slot.
- **Clips.** Where the mockup's square cut a part, the code clips at bounds: the mill's reflection
  and wing tips, Bot Talent's android below its waist, the Earth's glow. The ghost's and the
  comet's glows spill a few levels of alpha past bounds (3 to 9 of 255), unclipped.
- **The mill wears Clear Day.** In the theme it is picked in - Calm Night with no pick stored -
  the house is a dark gray that reads as nothing on a tile, and a tile is not repainted while a
  theme is previewed. millColorsOf builds MillColors for draw and drawIcon alike.
- **Shared colors.** The clockwork's four metals moved out of draw into the file's anonymous
  namespace, and Saturn's color into OrreryColors, so the icons draw with the scenes' own.
- **Checked.** The icons match the mockup's; every scene's frames are bit-identical to before (the
  eight scenes at eight times each, 256 x 160).

**A scene taken up fades in over a still of the one before** (Oj, 2026-11-09, "Scenes crossfade?",
then "A"). Of three ways - the scene left kept as a still and faded out over the new one drawn
live, both scenes drawn live through the fade, and a fade out and back in - Oj picked the first.
Both live would draw two scenes a frame for the length of the fade, about 40 to 60 ms at 4K on the
CPU backend for the Earth and the clockwork, and each scene would need a clock of its own: the cycle
time is a share of the shown scene's cycle.

- **The still is the frame on the screen.** On the first full paint after the picker asks for
  another scene, MillSceneForm::keepShownScene draws the panel's frame again into kept image 0: the
  form's surface, then the shown scene at the time that frame was drawn at. The surface goes in
  because the mill leaves parts of its frame open and draws on it. In the harness the still matches
  the frame on the screen bit for bit on the CPU backend, for every scene in createScenes - the
  Earth with its maps built.
- **Mid-fade the still is the blend.** A switch while a fade runs lays the scene fading in over the
  still kept before, through an opacity layer at the share it has reached, so one image is enough
  and the screen does not jump: within 1 level in the harness, Bot Talent to Chase broken off 0.43
  of the way for Ghost. A resize empties the kept images, and the scene is then drawn whole.
- **Only on a full paint**, by the 80% test the readings use. A still drawn in a partial paint would
  leave the rest of the panel to change at once; until a full paint comes, the scene being left
  goes on being drawn.
- **The switch frame is the still alone.** The scene taken up is not drawn under it, and its layers
  are prepared in that frame (9 to 47 ms at 4K). The fade's clock starts once the frame is drawn, so
  that time is a frame held on the still rather than a jump into the fade.
- **The share is worked out from the clock at each paint**: smoothStep over 555 ms, the length of
  the mill's theme crossfade. An AnimationController moves its value on its own timer between
  paints too, so a still drawn mid-fade came out a frame ahead of the screen - 14 levels in the
  harness.
- **Cost.** One kept image the size of the window for the window's life (28 MB at 3436 x 2051 on
  the CPU backend); one more draw of the scene left on the switch frame; a full-frame blend a frame
  through the fade.
- **Unchecked on Direct2D.** The still and the fade run through the backend's kept image and
  opacity layer, untried with the scenes. drawSoftEdge needs its target to be an
  ID2D1DeviceContext, so a still of the Earth may come out without its atmosphere's glow if the
  image's target is not one.

**A scene's options stand on a page of their own** (Oj, 2026-11-09, "if MillScene started with
another theme and then select Mill, its the theme list below is trimmed"). The Scene page held a
section for the mill's themes, one for the Earth's look and one per choice, each hidden while its
scene was not the picked one. A hidden control is not measured, and the menu is placed around what
its pages measure as it opens and keeps that window (AutoFit::No), so a menu opened on another
scene had no room for the themes and cut them when the mill was picked. Of three ways - the
options as pages of a PageControl sized for the largest, the menu placed again around its content
on every change, and the application's pages in a scroll box as Settings is - Oj picked the first.
Then the shape: one section, Scene Options, holding the page control; a page per scene with no
sections inside; a placeholder where a scene has nothing to set.

- **The room is the largest page's** - the mill's themes - whichever scene is picked, so a pick
  never changes what the menu needs. Under the Earth and the scenes with no options it stands
  partly empty.
- **Each picker is a column**: its caption in strong ink over its options - Theme, Look, Turn. The
  section captions carried the scene's name; a page shows only while its scene is picked, so the
  captions leave it out.
- **The section names the picked scene** (Oj, "Make Scene Options header name the scene"): Mill
  Options, Earth Options, rewritten on every pick in the heading style AppMenuPage::addSection
  gives a caption. The placeholder then says only "This scene has no options".
- **Compiled under clang only**, not run as the app. The arrow keys from the tiles into a picker
  pass through the page control there.

**The Earth's Turn gave way to hints of its gestures** (Oj, 2026-11-10, "Remove the Earth Turn
option. Add controls hints label instead"). Asked where the hints are written - stated by the
scene, as its choices are, or kept as the showcase's own text - Oj picked the scene: SceneGesture
is a name and an effect, and gestures() lists them. Asked whether SceneChoice goes with the Turn,
Oj kept it, with no scene stating a choice. The Earth turns eastward only, and a Turn value an
older config holds is no longer read. The showcase writes the hints a line each under a Controls
caption, the name in bold.

**A scene states its switches** (Oj, 2026-11-10, "orrery Show orbits option"). Asked whether the
option is a check box, which needed an on-off kind on Scene, or an Orbits choice of Shown and
Hidden through SceneChoice, Oj picked the check box. switches() names them, isSwitchOn() and
setSwitch() read and turn one by index, as chosenOption() and chooseOption() do a choice's. A check
box has no hover preview: a click turns the switch, and the readings start again. The Orrery keeps
its one switch in a view section of its own under OrbitsShown - a name without the space, unchecked
whether the config's names may hold one - and draws its orbit layers only while it is on.

**Each scene states its readout colors** (Oj, 2026-11-10, "Each scene states its own redout
colors"). Mockups first: each scene with its readout over the top right, against Calm Night's river
pair that every scene wore, and two pairs from its own palette - a dark field and a light series,
after the mill's pattern - with a second sheet asking whether the text belongs with them, the app's
light ink being unreadable over the Chase sky and the mill's day themes. Oj: "A with the text", then
B for the Comet ("less sticking out"). SceneReadoutColors carries the ink as well, light by default;
the Chase states CrowBody. The mill keeps its theme's river and takes the light ink or riverBottom
at half by the contrast against skyTop - contrastBetween moved from the cow into SceneHelpers for
it. The showcase writes the units and the chart's readings at two thirds of the ink, which needed
ChartAxisColor on FpsChart.

**A double click picks and closes the menu** (Oj, 2026-11-10, "double click on a theme or a scene
closes the menu"), on the scene tiles and the mill's themes. The first click of the double click
makes the pick, so the handler only closes: DoubleClickEvent::closeForm closes the menu and stops
the event, which keeps the form from taking the second press as another click.

## Scene draw

Every scene was first built as an animated HTML page on a 2D canvas, reviewed, and then ported.
The C++ follows the mockups shape for shape, and the CPU backend's frames were compared against
them by eye.

**The fill rule is the path's own, and SVG's is the default** (2026-11-17). A path starts at
FillRule::Nonzero, SVG's initial fill-rule: figures that run the same way round join where they
overlap, and a figure run the other way cuts a hole. Where a hole is meant and the inner figure runs
the same way, the path asks for FillRule::EvenOdd - the gear's rim and the escape wheel are the two
that do. The rule was even-odd in both backends before this, and the older code kept shapes that
could overlap in separate fills: the cloud puffs over the Earth, the pines on the lake shore, a
gear's spokes. Those may share a path now, and a ScatteredShapes batch may hold shapes that lie over
one another: the stars and the city lights, the asteroids, the tufts, pebbles and flowers, the
blades of grass, the rivets, the fence, the floor's planks and seams, the ripples. The change
follows SVG, whose fill-rule is nonzero unless the path states otherwise; Direct2D's sink had to be
told, its own default being alternate.

**What a fill costs differs between the backends.** The CPU rasterizer builds a coverage mask
over the path's bounding box, so its cost follows the area the path spans, whatever the shapes in
it cover. Measured at 3840 x 2160: 170 dots of 1.5 units scattered across the frame took 21 ms in
one path and 0.22 ms filled one by one; a box over the whole frame took 17 ms through the path
rasterizer and 1.3 ms as a rectangle fill, and with a gradient 19 ms and 9.3 ms. Direct2D builds a
geometry for every fillPath, so there the count of fills is what adds up. Direct2D was not
measured. So ScatteredShapes fills one by one on the CPU backend and gathers into one path on
Direct2D, and fillBox, with drawGlow through it, fills a rectangle whenever the frame only moves
and scales.

**Scattered shapes first shared a path on every backend**, on the reasoning that a fill per path
was the cost. At 3840 x 2160 that put the Chase's front grass at 41 ms of an 88 ms frame, and
every scene at 66 to 117 ms. With ScatteredShapes and the rectangle fills, averaged over eight
times of the cycle (milliseconds, before and after):

- Bot Talent 66 and 37, Ghost 87 and 37, Clockwork 111 and 61, Orrery 117 and 26, Comet 94 and 50,
  Satellite 103 and 56, Chase 88 and 28.
- At 1920 x 1080: Bot Talent 14.6 and 9.3, Ghost 21.4 and 8.3, Clockwork 24.5 and 14.4, Orrery 27.1
  and 6.6, Comet 23.2 and 12.1, Satellite 23.1 and 12.6, Chase 20.9 and 7.0.

A shared path no longer cuts a hole where two of its shapes overlap, on either backend: the fill is
nonzero, so shapes wound the same way join. The CPU backend still draws a ScatteredShapes batch one
shape at a time, for the cost stated below; Direct2D still gathers it into one path, which is now
safe whatever the shapes do.

**What is left is mostly what does not move.** At 3840 x 2160 the parts of a frame that are the
same at every time of the cycle - walls, skies, plates, ridges - take about two thirds of the
Bot Talent, Ghost, Clockwork and Comet frames and four fifths of the Orrery's: the Clockwork's
plate alone 40 ms, Bot Talent's stage 25 ms. Keeping them in an image (the backend's
pushImage and drawImage) would trade those for a blit of the whole frame, which measured 6.5 to 9
ms at that size.

PixelPath::drawEllipse and drawRoundedRect start a path of their own, so addEllipse appends an
ellipse as four cubics.

**Draw times**, CPU backend, clang Release, one thread, 800 x 600 (the Satellite at 800 x 450),
averaged over three frames: Mill 1.5 to 3.4 ms, Bot Talent 5, Ghost 4.6 to 4.9, Clockwork 6.2 to
6.8, Orrery 6.5 to 6.7, Comet 4.3 to 5.7, Satellite 5.4 to 6.8, Chase 4 to 4.7. Not measured
under Direct2D.

## SceneLayer

**Oj's shape** (2026-11-07): a scene prepares its still parts without a canvas, from the params,
and keeps them itself; draw lays each one in with a line at its place in the paint order. The first
proposal - one still image under everything that moves - could not have kept Bot Talent's
valance, which hangs over the swaying curtains.

**Measured** at 3436 x 2051 on the CPU backend, clang, frame times averaged over eight times of
the cycle, live and with the layers kept:

- Bot Talent 24 and 13 ms - the stage and the valance.
- Ghost 24 and 15 ms - the sky, the moon, the land with the tree and the fence, the tombstones.
- Clockwork 41 and 17 ms - the plate with its rivets and the lamp's glow; the pipes, the valve and
  the gauge without its needle.
- Orrery 19 and 9 ms - space and the Milky Way, and the far and the near halves of the orbits.
- Comet 28 and 20 ms - the two ridges and the lake's water, the ridges again upside down, the
  lake's shade and the shore.
- Satellite 29 and 22 ms - space above the limb, and the ocean.

In Oj's MSVC profile Bot Talent's stage alone was half of its frame. Layered frames match live
ones within two levels of a channel - the rounding of premultiplied pixels.

**Translucent and sparse parts pay since 2026-11-08.** Until then compositeSurface copied an
opaque run whole and took every other pixel one at a time, the clear ones inside the cut included,
and a layer was one rect round everything it drew. The Clockwork's pipes - an L along two sides,
5.6 million pixels cut and nearly all clear - were 6.6 ms slower kept, the lake's translucent shade
5 ms; the moon's halo, the tombstones, the shore's pines and the orbits were slower kept as well.
compositeSurface now takes eight pixels at a time (see Graphics-Types) and a layer keeps a band of
32 rows at a time, each cut to its own drawn columns - the pipes keep 0.6 million pixels. Each of
these was then measured in the frame, drawn live while the rest stayed kept, against all kept: the
orbits gain about 0.9 ms a half, the pipes 0.5 to 1.5, the lake's shade about 0.5, the moon 0.3 to
0.45, the shore and the tombstones about 0.2 - within a single run's noise, though each drawn
alone over and over agrees.

**The Chase's sky and grass, and the Comet's sky, are drawn live**: a gradient is as quick to fill
as to copy.

**Preparing costs** 11 to 47 ms a scene - a canvas the size of the scene for each layer, cleared,
drawn on and cut into bands; the Comet's seven layers cost the most. That is why the showcase
prepares only once two frames running were drawn at one size: a resize draws live until it rests.

**The bands** come from the first pixel that is not clear from each end of a row, so a covered row
costs two pixels. Every band is copied out, a whole frame's too; at 32 rows a band, a frame 2051
rows tall is 65 blits.

**The Comet's reflection keeps its ridges as layers of their own,** drawn upside down through the
upright frame: a layer fits the frame the scene is drawn in, so one prepared for the upright frame
could not be laid into the frame turned over inside the lake. They are laid in inside the lake's
path clip, which a layer does not see - the row along the lake's edge that the clip covers in part
is covered by the shore after.

Since 2026-11-15 a layer also fits a frame moved by whole pixels from the one it was kept for, on
any CPU canvas, and the Comet's lake mirrors through WaterReflection - see CometScene below.

**draw takes a shift** for Bot Talent's jolt - see BotTalentScene below.

**Direct2D draws layers live.** Its drawPixelView copies the bitmap up to the GPU on every call,
which a kept layer would pay on every frame. A layer kept on the GPU would need a backend call of
its own.

**Under a path clip** a layered frame differs from a live one: the kept pixels are laid in by
compositeSurface, which knows the clip's rectangle but not its mask - the same as the mill's
background bitmap. The showcase draws no scene under a path clip; Oj's profiles show none.

## pseudoRandom

**The sine and its multiple are taken in double** (Oj, 2026-11-09, "The distribution algorithm has
a flaw - it may put many lights into one spot", with a screenshot of a cluster of city lights).
Taken in float, `|sin| x 43758.5453` keeps 8 bits of the fraction above 32768 and 9 above 16384:
65 percent of the draws fell on a multiple of 1/256, and 20,000 draws gave 2290 distinct values.
Where one draw picks one of many, the picks bunched:

- A coastline town picks one of the 30,689 edges of the outlines it may stand on. 5800 towns stood
  on 1192 edges, up to 28 on one edge 0.1 degree long - the clusters of lights. In double they
  stand on 5215 edges, at most 4 to one.
- 65 percent of the land towns stood on 256 meridians 1.4 degrees apart.

The angle is still summed in float, so each draw moves by about the float's step: 0.0012 on
average and 0.0048 at most, over indexes to 100,000 and shifts to 99. About 1 draw in 430 lay
within that step of 1 and now falls just above 0, or the other way round, so in every scene a star
or a tuft here and there stands elsewhere. The town numbers come from a replica of the coastline
sites over the outlines without their grain and before the land map's weights.

To watch: the cast to float rounds a fraction within 2^-25 of 1 up to 1.0, about 3 draws in 10^8.
Nothing guards it.

## BotTalentScene

**Named Bot Talent** (Oj, 2026-11-14, "Rename the Puppeteer to Bot Talent"). The name reached the
classes, the modules and the folder: BotTalentScene, BotTalentAct, BotTalentColors and
Scenes/BotTalent. puppeteerX and PuppetShowAct kept theirs - the android works the marionette
there, and is its puppeteer. A pick stored as "Puppeteer" is not found by name, so the showcase
opens on the mill.

**The icon is the android from the waist up, in the ta-da V** (Oj, 2026-11-14). Of a ta-da, a hat
trick and a guitar standing whole and a portrait from the waist up, mocked up from the scene code,
Oj took the portrait. Its first gesture, one arm raised straight, read as a salute; of four others
he picked both arms up. Standing whole, the android is tall and narrow: it read small in the
96 x 64 slot and as a speck on the menu line's 16. From the waist up the face, the hat and the
lights stay large at both. The marionette it replaces read as strings and specks at either size.

**The acts** began with Oj's "the curtain periodically close for a moment, and when it open again
the android is in a new pose making a new trick". They were drawn in an HTML mockup first and
ported number for number. Oj's picks on the mockup:

- The strings cut performed in a top hat with a wave of the wand, not a snap of the fingers.
- The marionette waiting on a stand, and the curtain shut for 0.6 seconds.
- More acts: all three instruments, "the more the better", each an act of its own between the
  others; the head in the gator's mouth; the wolf through a hoop; and a kettlebell "with a shaking
  floor when it dropped".
- "The current order is all right" took the mockup's order.

**The code's shape was Oj's pick**: a module per act under Scenes/BotTalent on a BotTalentAct base,
the props as sprites and effects - TopHatSprite, RabbitSprite, a whole GatorSprite,
MusicNotesEffect, SparkleBurstEffect. The mill's gator head was renamed GatorHeadSprite, so the
whole gator could take GatorSprite. The wolf is WolfSprite as the Chase draws it, its coat moved
into WolfCoats for both scenes to share.

**The jolt shifts the kept stage**, Oj's pick over drawing the stage live while it shakes.
SceneLayer draw took a shift, rounded to whole pixels where the pixels are kept. Through the shake,
kept and live frames differ by up to 77 levels along sharp edges - the part of a pixel the rounding
drops; before the landing they match within 1 level.

**Where the port differs from the mockup:**

- The mockup aimed the android's head at a point of the gator's mouth that left out the neck's
  offset of 30 units. The port takes the offset in, and the head sits deeper in the mouth.
- The ball's roll stops at the marionette's stand. At 600 units across the mockup rolled the ball
  and its rider half behind the left drapes.
- The kettlebell's landing dust is the mockup's ten puffs thrown out either side. A first cut drew
  DustPuffEffect, the Chase's, which puts six puffs in a row under what lands.

**The ballet** came next, from Oj's "dances ballet in a ballerina skirt". The mockup offered a
classical tutu, a stiff disc at the hips, and a romantic one, a soft bell to mid-calf; Oj took the
classical one and the place after the drum ("Classical, order is OK"). The tutu lies between the
pelvis and the torso in the paint order, so the android wears it as it wears the hat: AndroidPose
took wearsTutu, tutuTurn and wearsPointeShoes, and ChestLights took Pink for the ballet's one
light. In the grand jete the legs go out 11 to 15 degrees below level: flung out level, they hid
behind the disc, and the leap read as a sit.

**The curtain call** closes the show, from Oj's "all the artists giving nods while bouquets are
tossing at the stage", and on the mockup "The wolf's waving its tail like a happy puppy". The
cast is the gator from the left wings, the marionette freed of its strings as Strings cut leaves
it, the android doffing the top hat for the rabbit, and the wolf facing them. A bow seen from the
front is the upper body shortened by 30 percent with the face dropped, so AndroidPose took bow.
WolfPose took wag, which sweeps the tail 180 times a cycle and shortens it as it passes the
middle. MarionetteSprite took standingMarionette. The wolf's jaw stays nearly shut, at 0.18:
opened as wide as in the hoop act, his teeth showed and he looked about to bite. Each bouquet's
thrower and the height of its arc came from the mockup's random numbers, written into the table.

**Checked** in the clang harness: every act's frames against the mockup's at the same times at
3:2; every act at 16:9, 4:3 and 600 x 900; kept frames against live ones through the jolt. Unbuilt
under MSVC.

**The stand goes in a puff of smoke** (Oj, 2026-11-14, "second magic wave and the stand disappeares
too"). In Strings cut the android waves the wand a second time, at the stand, once the strings have
gone. Of three ways out, mocked up from the scene code - fading as the strings did, a puff of smoke,
a wipe from the top down - Oj took the smoke. Asked whether the stand stays gone through the curtain
call, he had it back, bowing with the cast. The bow bends the pole into an arc rather than
shortening it as the android's does: a pole has no face to drop, and seen from the side the arm dips
like a head.

**The stand left the kept stage layer** for it. A kept part cannot be taken away by one act and bent
by another, so the stand is drawn live, right after the layer, by the act's StandPose. Through the
kettlebell's jolt it now moves with the live parts, by the shift exactly, where the floor moves by
whole pixels - up to 67 levels apart on its edges.

**The first wave dropped the hand in one frame.** Its circle ended a turn and a half in, at the top,
16 units above where it started, and the offset was cut off at 2.4 seconds. A wave now holds where
its circle ends, which moves the hand by those 16 units until the beat takes it at 3.

**Checked** in the clang harness: the other acts unchanged but for one pixel by one level; the
delivered code equal to the mock Oj saw in 245 frames, Strings cut and the curtain call every tenth
of a second among them. Unbuilt under MSVC.

**The guitar and the drum became one act** (Oj, 2026-11-14, "Merge playing guitar and drums into
one - a drums set with a pedal"): a one-man band, the guitar in the hands and the bass drum under
the foot. It took the guitar's place, sixth, and the show, one act shorter, comes round in 140
seconds. On the first mock the bare hand struck the cymbal; Oj had the android keep a stick behind
its ear for it ("He stores a stick to hit the cymbal behind his ear"), and then show only a short
end of it ("Only a short tip is out initially"). The snare at the waist, the stick twirl and the
roll went with DrumAct.

**The bass drum lies on its side** so its pedal shows. Seen from the front, the drum would hide the
beater and the foot on the board. The android's left ankle stands on the footboard 14 units from its
hinge, its sole turned along the board, and the kit stands 92 units to the left, where the leg
reaches the board with its knee clear of the beater.

**AndroidSprite took androidHeadToUpper** for the stick to follow the head as it turns. drawHead
places the head through the same matrix, so the head draws as it did.

**Checked** in the clang harness: the act equal to the mock Oj approved, and the thirteen other acts
equal to cdac6e4 at the same act times and the same time of the cycle. Unbuilt under MSVC.

**The android goes in a puff of its own** (Oj, 2026-11-14, "Third wave and he disappears himself
with a puff, hat drops to the floor, smoke is still there when the curtain closes"). The third wave
took the ta-da's place. The android stands still from 6.8 seconds, so its hat's place on the head is
fixed when it drops. It fades under the smoke over a tenth of a second rather than going at once:
gone in one frame, its head and the raised wand stood out of the column as it thickened. From the
puff the hat is the act's own, placed by androidWornHat, and falls from rest at 1700 units a second
each second - about 0.6 seconds from the head to the floor. The stand's smoke and the android's are
one drawSmoke, the stand's frames unchanged.

**Checked** in the clang harness: the act equal to the mock Oj approved; every other act, and
Strings cut before 6.85 seconds, equal to the build before it. Unbuilt under MSVC.

**Four androids dance the little swans** (Oj, 2026-11-14, "a team of the same model is performing
Swan Lake in tutus with almost synchronous moves"). Oj placed it after Strings cut, without the
stand, and had the tutus differ a little; TutuSprite took TutuLook for it, and AndroidPose tutuLook.
The hands are joined at the middle between two dancers' pelvises, so a dancer running late drags no
hand away from its neighbor. The scene hangs the marionette only while the stand is there, so it
hangs on nothing here.

**The act ends dancing**, Oj's call after three endings: down on both knees with a bow ("The last
pose is not great"); a fold over a leg stretched along the floor, dropped before he saw it - at this
spacing each head and leg landed on the next dancer; and one knee down with the hands joined or the
arms raised ("lets drop the finale, they just continue dancing"). The endings needed each leg to
kneel on its own; that went with them, and AndroidPose kneeling is as it was.

**Checked** in the clang harness: the act equal to the mock Oj approved; every other act equal to
the build before it at the same time of the cycle. Unbuilt under MSVC.

**A ball gets away and the android stops it with its leg** (Oj, 2026-11-14, "One ball is trying to
escape, but he is able to catch it with his leg"). The first mock raised the right leg out to the
side and caught the ball on the shin against the turned-up foot, about 35 units past the right hand.
Oj asked for the lunge, which lets the ball get further, then for the android to balance through the
pause ("during the dramatic pause he is balancing not freezes"). Two other leg shapes were tried in
stills: the knee out with the shin upright, where the ball on the toes looked stuck to the shin; and
the ball in the crook of a slanting shin, where the foot read as part of the shin.

**The trick comes late in the act**, from throw 18 at 5.04 seconds (Oj, "shift the escaping ball
forward", which he meant as later in the act). The android has the cyan ball back in hand at 8.52
and juggles on into the curtain. The wild throw must leave the left hand, since the held balls
restart on schedule only after an even throw.

**The other two balls are held through the lunge.** The cascade places a ball in flight about the
upper body, so a ball thrown while the body moved 62 units would have traveled with it. Which ball
each hand holds is chosen so the restart keeps the schedule: the kick stands for the wild ball's
throw 24, the right hand throws its ball as throw 25 and the left as throw 26. The wild ball itself
is placed in the frame, each of its flights at the cascade's gravity between the poses at its two
ends.

**Checked** in the clang harness: the act equal to the mock Oj approved; before 5.04 and after 8.52
seconds equal to the build before the trick, and every other act too. Unbuilt under MSVC.

## ClockworkScene

meshWith places the driven gear's phase so that the teeth past the line of centers, counted on
each gear, add up to half a tooth: the driver's tooth stands in the driven gear's gap.

The counts close the cycle. The pendulum's 20 swings are 40 crossings, so the 20-tooth escape
wheel turns twice, and the 30-tooth gear on its arbor passes 60 teeth. From there 60 teeth pass
the 12 and the 36, and the 12-tooth pinion on the 36's arbor passes 20 to the 40, the 20 and the
15. Every gear moves a whole number of teeth, and each spoked one a whole number of spoke
spacings: the 36 turns 600 degrees past 6 spokes, the 40 half a turn past 8, the 15 480 degrees
past 3.

## OrreryScene

The belt lies between Mars and Jupiter on screen and in the drawing order: the outer planets on
the far side, the far half of the belt, the inner planets on the far side, the Sun, the inner
planets on the near side, the near half of the belt, the outer planets on the near side.

## shadeBall

The shade is built in a frame turned so the light comes from +x, from two arcs: the half disc on
-x, slightly larger than the ball so its antialiased rim is covered under the clip, and the half
ellipse of the terminator, swept one way or the other by the sign of `toViewer`.

## CometScene

The reflection draws everything above the lake a second time through a mirrored frame -
`Translation(0, 2 * lakeY) * Scale(1, -1)` - under a clip to the lake and a 0.42 canvas opacity,
which roughly doubles the sky's cost. The afterglow is drawn between the far ridge and the near
one, so the near ridge hides the landing itself.

**The dust tail opens from the nucleus** as a quarter ellipse over its first tenth (2026-11-08).
The mockup started it at full width with a straight edge across the head, and at 3436 x 2051 Oj
saw that edge through the coma's glow as a square butt. Rendered against it: a half circle round
the head read as a blunt capsule, and a nose a fifth of the tail long grew a belly on the fanned
side. Oj picked the tenth.

Then (Oj, 2026-11-15 15:09) "Use water reflections in Comet". The lake mirrors through
WaterReflection with the Mill's ripples - 0.4 units of reach at its top row, 4 at its nearest - and
the 0.42 it was dimmed by. Nothing of it can be the kept still part: in the upright sky the stars
and the landing's flash lie behind the far ridge and the comet and its glow between the two ridges,
and a still part is drawn under all that moves. So the Comet passes an empty `still`, and
WaterReflection takes an empty one as nothing to keep: the CPU way draws no still bitmap, and off
the CPU the surface's image 6 is left alone. That matters in the showcase, which draws every scene
on one surface: had the Comet filled image 6, the Mill, coming back, would have found it kept and
laid in the Comet's.

The ridges in the mirror stay kept layers. SceneLayer draw fits a frame that differs from the params
by whole pixels across and down, on any CPU canvas, so the layers prepared upside down for the
upright frame lay into WaterReflection's own canvas, whose frame stands the lake's top row up.

At 3840 x 1975 in the container the Comet's frame went from about 15.4 ms to 20.4 with the
reflection; drawRows' loop over the rows alone was 5.6 ms of it, and the Mill's 4.75. The loop
scaled each channel apart and divided by 255 at every pixel. It now looks the scale up in a table of
the row's 256 coverages and scales blue with red and green with alpha in one multiply each, with the
columns whose source lies inside the band in a loop of their own: 1.5 ms for the Comet's rows, 1.56
for the Mill's, the Mill the same to the byte. The Comet's frame is about 16.4 ms. The lake reaches
both sides of the frame, and a row moved sideways left the columns it moved off unmirrored, a ragged
dark edge; those columns repeat the band's side pixel now. The Mill's pond never meets the frame's
side with a row moved, and its frames are unchanged. Off the CPU the strips leave that edge as
before - not looked at on Direct2D.

Then (Oj, 15:33) "the forest doesn't reflect": the shore's pines were drawn after the lake and never
in its mirror. They are mirrored as the ridges are, a kept layer drawn upside down - m_mirroredShore
- laid in last, since they stand nearest. The frame costs no more that the container can tell.

**The 4K frame, measured and shortened** (2026-11-20). Oj sent the Comet at 3840 x 2160 reading
21.46 ms and 45 FPS on the CPU backend, and asked for optimization. A temporary per-phase trace
(`CLAFI_COMET_TRACE`, removed after the pass) timed the scene's own parts in the Windows Release x64
CLI, rendered headless at 3840 x 2160: sixteen frames from `--at 2` for the fall, three at 12.4 for
the landing and three at 18 for the afterglow. Mid-fall, averaged over the steady frames of the
fall, the frame was 20.37 ms. Its parts in one frame: the sky 0.48; above the lake 4.13 (the far fog 0.6, the comet's
light 1.4, the valley fog 0.7, the stars 0.3, the far ridge 0.35, the near ridge 0.2, its rim 0.3,
the comet 0.25); the lake 12.38 (the main reflection 6.0 - the mirrored scene 2.3, drawRows 1.9, the
blit 0.4 and the mirror canvas's clear 0.6; the stone's reflection 3.6; the glitter 1.76; the lake's
water 0.3 and shade 0.4; the shore 0.15); the constant haze 2.0; the near fog 0.97; the foreground
0.49.

Four changes, each measured on its own:

- **The glitter field is a table built once.** What the field gives a sparkle before the light moves
  over it - how far down the path it stands, how far across, the water's own share, the twinkle's
  rate and phase - is worked out once and kept. A frame asks only where the light is. The stone's
  exclusion band left the loop as well. The field's share of the glitter fell from 0.9 to 0.75 ms.
- **The stone is mirrored through a patch of water, not the whole lake.** `drawRows` walks only the
  columns the water it is given covers, and the patch around the stone's base covers 460 of the
  frame's 3840 columns; the patch is read with the lake's own `Ripples`, so its rows still move with
  the water's ripples. The pass went from 3.6 to 1.4 ms; what the patch leaves out mirrors nothing,
  and the frames are the same to the byte.
- **The row loop is spread over the cores.** `WaterReflection::drawRows` hands its rows out in
  stripes of 64 when the band covers a million pixels or more, and works a smaller band on the
  calling thread, where waking the helpers would cost more than the rows. The Comet's main band
  covers 2.3 M pixels and takes 0.5 ms against 1.9. The Mill takes the same path and is unchanged in
  every frame.
- **The glitter's clip is a rectangle.** The lake's outline was a path clip, which builds a coverage
  mask of 9 MB every frame; the lake is a rectangle, so the clip is the rectangle, and the CPU
  backend intersects its clip box instead of rasterizing. The clip's 0.6 ms became 0.1.

After: 16.74 ms mid-fall, 3.6 ms less, 18 percent, and 19.4 ms at the afterglow - measured
before the clip change, which takes 0.45 of that off. The frames of the check - 28 at 3840 x 2160, the
Comet at the three phases, the Mill in Clear Day and Midnight and the Chase in Clear Day - are bit
for bit identical to the same renders from the unchanged tree.

What is left, in the order the numbers put it: the main reflection's mirrored scene, 2.3 ms of the
stars, the comet, the two ridges and the shore drawn a second time into the band's canvas; the
constant haze, 2.3 ms over an ellipse of 3.9 M pixels, which is memory-bound in the rasterizer's
glow; the three fog bands, 2.1 ms of build (1.3, in three `spreadOverCores` calls) and blit (0.8);
the comet's cold pool on the far ridge, 1.4 ms, half of it the clip's mask over the whole ridge; and
the stone's pass, still 1.4 ms of clearing and blitting 605 rows for an image 150 rows deep. The
last needs a band the caller states, which is a change to WaterReflection's interface.

## EarthScene

Called SatelliteScene, and Satellite in the showcase's picker, until 2026-11-09; the notes below
from before then say Satellite.

The globe is an orthographic projection, looked at from latitude -20 with its north turned 0.22
radians off the vertical; its radius is 1.15 times the larger side of the frame, so only a cap
shows.

**The terminator is a straight line** through its points on two rows of the frame. The first
version drew the night as five fills of different reach to soften the edge, and they banded
visibly. One gradient across a straight line has no bands, and over the small cap in view the
line stands in for the curve.

The coastlines are Natural Earth's land at 1:110m with a grain added, a point every 0.1 degree of
arc - see the entry of 2026-11-08 below. A shape is drawn only when some of it is on the near side
and what is left of it reaches the frame.

**A shape across the rim is clipped there**, by Globe::nearSideOf: the outline is cut into the
stretches in view, and each is joined along the rim to the next stretch that comes round, the way
the outline turns. A coastline knows its turn from the shoelace sum of its corners, in longitude
and latitude, which turn as the Earth seen from outside does. A shape can come out as several
loops, one subpath each. The first version moved each hidden point onto the rim at its own angle
and joined them straight. Oj's video of 2026-11-07 showed a vast straight-edged wedge sweeping over
the globe: while Eurasia's north coast passed behind the point opposite the viewer, its points
jumped round the rim, and the straight joins cut across the face. Joining each stretch to the
next one along its own outline, instead of along the rim, filled the whole disc whenever a coast
dipped behind twice.

**The joins rely on every coastline being a simple polygon.** A coast that crosses itself turns
the other way inside the crossing, and when that part dips behind, the join runs the long way round
and fills the disc outside the shape. Japan did, at Hokkaido, until its two northern corners were
swapped. The grained outlines were checked: no edge crosses another within 120 points of it.

**Antarctica's legs to the pole are left out on the sphere** (Oj, 2026-11-11, "antarctica is
glitching", with a recording of a slow drag near the South Pole). Its outline closes along the map's
edge, so it runs down the 180th meridian to the pole and back up beside itself; after the grain the
54 points of each leg stand within 2.4e-8 of the other's, one path on the sphere. When the rim
crosses that path, its two crossings stand at one angle, and which of them the walk round the rim
takes first follows the rounding. With the pole in view, the stretch over the pole joined itself,
and its loop closed with a chord across the rim's arc, so the ice between the two dropped out. A
drag moves the rounding from frame to frame: in the recording the strip of ice along the limb, left
of the peninsula, went for single frames (129, 132 and 191 of 268) and the rest of the globe moved
smoothly. outlineOnEarth leaves out every stretch that runs out and back over itself. Antarctica's
is the only one, 107 of its 2543 points; its lonLat stays whole for the towns' grid and the coast
distances.

- Measured with a probe on the container: EarthScene's own nearSideOf on the grained outlines,
  through a hook in a copy of the scene, its loops summed as coverBand sums them, against the
  outline's inside in longitude and latitude, 100 x 100 samples over the disc. Views turned so the
  rim runs through the legs: before, 46 of 300 off by more than 20 samples, worst 73; turned on by
  60 steps of 2e-5 radians each, 8 of 70 views flipped between right and wrong from step to step and
  2 were wrong at every step. After, the worst of the 300 is 0 samples and none of the 70 flips.
  Over 300 random views the worst went from 21 to 0.
- Not rendered in the scene: the frames of a drag over the pole were not reproduced here.
- Probe and patch in Claude Output\Antarctica Rim.

**The ocean is a layer of its own, and space stops at the limb** (2026-11-08). In Oj's MSVC profile
the Satellite was the slowest scene; the ocean's gradient, laid through the globe's clip over the
whole frame, took 4.5 ms of a 34 ms frame in the harness, and below the limb the kept space was
copied only to be covered. Kept, the ocean costs 2 ms, and space reaches only the lowest point of
the limb in the frame, a little past it for the edge's antialiasing. The night is a box over the
frame rather than a quad far past it: its gradient holds its first stop, which is clear, before its
start, and the quad's rasterizing cost 1.5 ms. Live frames came out the same bit for bit, layered
ones within a level.

After the fill and stroke changes in Graphics-Types the parts at 3436 x 2051 are the night 3.3 ms,
the coastlines and clouds 3.7, the atmosphere 3, the kept space and ocean 4.6, the globe's clip 1.6,
rasterized anew every frame.

**The clouds were lumps with soft edges, some clusters carrying one or two smaller lumps overlapping
them** (2026-11-08), until the maps below took their place. Each cloud was three translucent
ellipses in a row, a larger one in the middle, and every one of the 90 read the same - Oj:
"repetitive like water molecules", the overlaps showing as lenses. Rendered against it: one lumpy
outline each, streaks with smaller lumps, a lump with a brighter core; then each blurred. Oj: "they
have to be blurred", the softest of the blurs "the most natural", and "let them be lumpy and some
randomly overlapping". The edge is four waves of 2, 3, 5 and 9 round an ellipse, their starts drawn
for each lump; the soft edge is the Shadow layer, the outline 0.8 of the size so the fade keeps the
cloud about as large. Lumps are filled one by one, so an overlap shows brighter rather than one
fill covering them all. 45 percent of the clusters carry a companion, 15 percent two. Each
lump takes 0.35 to 1.45 of the cloud color's opacity, on Oj's "randomize their opacity too": some
read as wisps, some as dense. At 3436 x 2051 on the CPU backend the clouds cost about 4 ms a frame
more than the three ellipses did, after rasterizeGlowMask's rows were narrowed - see Graphics-Types.

**The atmosphere is three glows** (2026-11-08). Its rings were three flat strokes, and Oj saw their
edges: "There are visible sharp atmosphere edges". Rendered against them were the three rings soft,
one wide haze with a soft line, and soft hazes with the line kept sharp; Oj picked the three soft.
Each ring is an OuterGlow with the limb's gradient as its brush, reaching 0.02, 0.005 and 0.016 of
the radius at 0.3, 1 and 0.34 of the color's opacity. The line is centered at 1.001 of the radius;
at the strokes' 1.003 its glow left a dark gap between it and the ocean. With the glow's mask kept
in runs - see Graphics-Types - the rings cost what the strokes did, about 3 ms at 3436 x 2051.

**The clouds float a hundredth of the radius above the ground** (2026-11-08). Drawn on it, under the
globe's clip, they read to Oj as glued to the surface, and more realistic on a larger radius.
Rendered at 1, 2 and 3.5 percent, Oj picked 1. The lumps lie on a sphere that much larger, cut at
its own rim, and drawn over the night, the sea's glint and the city lights.

**A lump faded into the haze as it neared the limb**: its opacity rose from nothing where its center
is on the rim to whole where the center faces the viewer by 0.12. Drawn whole up to the rim, a lump
near the limb stood in the sky with space under it, and its far side showed in the ring between the
Earth's edge and the sphere's rim, down to sqrt(1 - 1/1.01^2) behind it - drawn as the near side of
its outline mirrored through the plane of the rim, before the ocean, whose disc hid what fell inside
the Earth's edge. Seen that slantwise a lump is a thin streak sliding along the rim: the far part
grew along the whole of it in half a second as the rim swept through it lengthwise, and the near
part narrowed into the rim. Oj, from a video: "They like stretching out and back to 0". Rendered
against it, as 20 seconds of the limb: no far side, where a lump narrows into the rim up in the sky;
and a fade toward the limb, light and strong. Oj picked the light fade, and the far side went with
it, being behind the rim and so faded out whole.

Each lump's color was mixed with the night's stop by that stop's opacity, at the lump's own
opacity, which leaves the pixels the night laid over the lump would; a lump wholly on one side of
the night's gradient takes that side's color solid, the rest a gradient. With the clouds raised and
the atmosphere soft, a frame at 3436 x 2051 on the CPU backend went from 22.8 to 23.6 ms, measured
in one run against the frame before either.

**The clouds are three layers of map** (2026-11-08). Oj asked for layers "with proper clouds bigger
and more widespread and translucent, with layers rotation slightly differ by angles and speed, draw
them all on top of each other", each worked "in a separate thread", and for mockups first. The
mockups drew maps of value noise sampled on the sphere, in Python; Oj picked variant A: puffy heaps
at 0.6 percent of the radius, a patchy sheet at 1.1 on an axis leaning 5 degrees, streaks at 1.8
leaning -6, at 0.9, 0.55 and 0.45 of the cloud color's opacity, with that opacity raised 2.2 times
(0x5C to 0xCA). The recipes in CloudMap are the mockups' own, seeds 11, 21 and 31, covers 0.32,
0.45 and 0.30, each cut at the quantile of its noise.

**The layers drifted back and forth until 2026-11-09.** The mockups turned them at 0.985, 1.02 and
1.05 of the ground's speed, which is 1.97, 2.04 and 2.1 turns a cycle, and would have jumped where
the cycle starts over. Each drifted as a sine instead, once a cycle, its amplitude 2 (speed - 1)
radians so that it moved as fast as the mockup's at its fastest: 1.7, 2.3 and 5.7 degrees, the three
starting at different points of the sine. A steady drift replaced it - see the entry of 2026-11-09
below, "The clouds drift steadily east".

**Two looks, one switch** (2026-11-08). Oj wanted the realistic look of the mockups and "more
stylized clouds", both, switched by a setting, and picked "Two-tone" of the stylized mockups (flat,
two-tone, soft flat): each layer shows 0.55 of its opacity where its cover passes about 0.31, and
all of it past about 0.65. The setting was to be app-wide on the Scene page, "It has nothing to do
with performance, it's a look"; then "the UI should clearly tell which scene have this setting,
after a theme selection" - so the showcase shows it captioned with the scene's name, only while that
scene is picked, where the mill's themes stand while the mill is. Scene::offersLooks lets the
showcase find the scene without naming it; the look is a plain value on Scene, set before a frame
rather than handed in SceneParams, so a change shows on the next frame instead of the one after a
prepare.

**The maps are built on the first draw, off the paint.** In the container (2 cores) the three take
1.1 s; std::lerp in the value noise took 2.2, its checks for exact ends costing as much as the noise
around them. Built in the constructor they would cost every MillScene launch that much processor
time, the Satellite shown or not. The scene draws no clouds until they are ready. MSVC's
std::future default-constructs the value it carries, and CloudMap has no default, so the future
carries a unique_ptr.

**Every pixel is projected back onto each layer's sphere**: the screen's tilt undone, the depth
from the radius, the layer's axis tip undone, then longitude and latitude by two arctangents. The
plain C++ cost 78 ns a pixel for the three layers - 34 ms of a 1600 x 900 frame on the container's
2 cores, against 5.6 for the rest of the scene. Written for AVX2, eight pixels at a time, with the
map's texel and its right neighbor read in one 4-byte gather (each row keeps its first texel again
at its end), it came out within one level of the plain version. At 3436 x 2051 under a scale of 2.5
it still took 18.7 ms on 2 cores, so from a scale of 2 the layers are worked out at every other
pixel and row. Blending the finished alpha between those points cost 6.7 ms but left the two-tone
edges in 2-pixel steps; blending each layer's cover and haze and cutting after keeps the edges as
sharp as at every pixel, for 10.8 ms. Laying the 39 bands in costs 2.2 ms more, on the paint's
thread. On the container's 2 cores the whole frame there went from 25 to 33 ms with the lumps to 36
to 44 with the maps; the projection's part shrinks with every core a machine adds, and the lumps'
4 ms are gone. Under Direct2D the bands are uploaded as bitmaps every frame.

**Eight pixels at a time skip the layers that show nothing there** (2026-11-08). Oj saw two cores
busy while the Satellite ran: the clouds' 20 ms of processor time a frame at 3436 x 2051, spread
over the cores, which at 50 frames a second is a core's worth. Timed apart, the points took 8.5 ms
of it and the pixels 12. Merging the per-pixel passes into one - each layer's cover and haze spread,
cut and combined in registers, then shaded and written - saved nothing, the pixels' arithmetic and
not their memory being the cost. What saved it: a pixel's cover lies between its points' covers, so
where all the points 8 pixels blend from fall at or under the cover a look starts showing at (0.28
stylized, 0 realistic), that layer is skipped, and 8 pixels no layer shows are written clear. Frames
came out bit for bit as before; the pixels' part fell from 12 to about 3.5 ms stylized and 5
realistic, the clouds from 20 to 12 ms of processor time.

**The bands were worked out while the ground was drawn, for one build** (2026-11-08). Oj, after the
skip: "the frame rate is what I after". His frame at 3436 x 2051 was 16.5 ms on the paint thread and
48 a second, and Task Manager's two busy cores stayed busy in the Orrery while MillScene read 92
percent of one core there - one paint thread moved between two cores, the cloud helpers being the
thin spikes on the other 22. startClouds handed the bands to a spreadOverOtherCores before space was
laid in, one std::async starting the helpers and waiting for them, and drawClouds waited after the
city lights. On the container's 2 cores the frame went from 33 to 44 ms to 25 to 32. On Oj's machine
it read 17.18 ms and 46 a second, as before, at 263 percent of a core against 142 to 170, and
Windows counted about 800 threads more - most likely MSVC's thread pool growing under a std::async
task that waits on others it started, not measured. The bands finish in about a millisecond on 24
cores, so there was little to hide; the split went back to the paint thread working on the bands
beside the helpers.

**On a large globe the points stand every 4th pixel** (2026-11-08), on Oj's "If B gives less Co2
that's welcome too". With the skip, the points were 8.5 ms and the pixels 3.5 of the 12 at every
other pixel; at every 4th the points take about 2.5 and the clouds about 6.5 ms of processor time,
7.5 realistic. Inland the frames match every other pixel to the eye; at the limb, where the maps are
squeezed most, the faint high streaks in the haze over the Earth's edge break into 4-pixel steps
("Satellite clouds - every 4th pixel.png", shown to Oj before he asked for it). Working the strip
out at every pixel was offered, for about 3 ms more.

**The step looked at the wrong scale, and the app never left 1** (2026-11-08). Oj's CPU profile of
that build (35 s at 3436 x 2051, 250 percent): the paint thread 95 percent of a core, 24 helper
threads together 1.15 cores, 95 percent of their samples inside rasterizeCloudBand and none
spinning: about 25 ms of cloud work a frame, the full-resolution figure. MillScene draws in device
pixels and states its scale through metrics, so the canvas transform the step was chosen by is 1
there; the harness drew under a scale of 2.5, which is where every measurement of the steps came
from. The step now follows the globe's radius in pixels, 3200 and up taking every 4th: the harness
frames under a scale stay as they were, and the same frame drawn without one (as the app draws) went
from 33 to 37 ms of cloud work to 4 to 7 on the container.

**The bands are laid in on all the cores** (2026-11-08). The same profile put 5.2 ms of the paint
thread's frame on laying in bitmaps - 3.0 the space-and-ocean layer, 2.1 the cloud bands - against
1.8 left for the clouds' own share, about 0.5 after the step. SceneLayer and drawClouds hand their
bands to Canvas::drawPixelViews in one call, which the CPU backend spreads over the cores in strips
of rows; see the Graphics-Types working note. Frames come out bit for bit as with the bands laid in
one by one.

**The form's fill under the scene stays.** The profile put 1.4 ms on MillSceneForm filling the whole
window under the scene panel, and filling only the strips round the panel would save it - but the
Mill draws on that fill. Drawn on a clear canvas it leaves 393,000 of a 900 x 600 frame's pixels
short of opaque, and Bot Talent a row across the frame about 1 percent short; the other six
cover their frames whole. Leaving the fill out needs the scene to say it covers its frame, and no
Scene says so yet.

**The land is worked out per pixel** (2026-11-08). Oj: "Make land more detailed. Like mountain
ranges". Four looks were rendered from the scene ("Satellite land - four looks.png" and two more
sheets in Claude Output\MillScene Scenes): relief over the flat colors, relief with land cover,
stylized terraces, and terraces with flat zones. Oj picked "B+D": the second for Realistic, the
fourth for Stylized.

- EarthMap packs four bytes a texel: height, the two slopes and the variation of the detailed
  relief at 4096 by 1024; height and slopes of the broad relief, and dryness, forest and tundra, at
  2048 by 512. A slope is kept as the square root of its share of the steepest, 200 per radian -
  the steepest built is 149 - so a gentle slope keeps its grain. On the container's 2 cores the
  maps build in 1.9 s, and readLand takes 7.3 ns a point on one core.
- The color is worked out at the points and spread between them. The stylized bands and tones of
  slope are cut at each pixel from the spread height and light, so their edges stay sharp; 8 pixels
  no band or tone reaches pass them over, and points no covered pixel reads are not worked out.
  Working the color out at every pixel had cost 12 ms of processor time a frame at 1600 x 900.
- The coasts went first through a pushClip of the coastlines, the CPU clip mask read back into the
  pixels. That took 4.5 to 5 ms of the paint thread at 3436 x 2051 - about what the flat fill it
  replaced took - and left Direct2D to cut the bands itself. Each band now works out the
  coastlines' coverage from the area each edge sweeps in each cell, summed along the row, as font-rs
  does, on all the cores, and both backends lay the same pixels in. The coasts match the clip's to
  within an antialiasing step.
- Inside the disc's path clip, Canvas::clipBox() stands in the clip's own coordinates, not the
  canvas's pixels: under a canvas scale the land came out cut to the scaled width. The land is cut
  to the canvas, and the backend's clip does the rest.
- Measured on the container, a frame: at 1600 x 900, 2.9 to 4.2 ms of processor time and 1.7 to
  2.4 of the paint thread, against 0.7 to 1.0 for the flat fill; at 3436 x 2051, 9 to 13 ms of
  processor time, of which the paint thread keeps about 1 to lay the bands in, against 5 for the
  flat fill. The clouds came out bit for bit as before once the sphere's points were shared with
  the land.

**The land is read as fine as the ground a point stands for** (2026-11-08). Oj sent a recording at
dusk, 2296 x 1198: "it shimmers. I closed my eyes on that on clouds because on atmosphere that can
be mistaken with air turbulences but on the terrain that's no so great". The maps were read at their
finest everywhere. The whole visible cap faces away from the viewer - its depth stays under 0.7 -
and toward the limb the ground between two points grows as one over the depth, so the ridges and
the slope light, which carries their finest detail, were sampled too sparsely and flickered from
frame to frame.

- EarthMap keeps both maps as pyramids of 8 levels, each averaged 2 by 2 from the values of the one
  before and packed only then, and reads each point between its two nearest levels, the way a GPU
  reads a mip-mapped texture. The broad relief is gone as a map of its own: it is the relief read
  no finer than level 2.75. Against the stylized renders Oj approved, level 2.5 left Tibet spotty
  and level 3 lost the Atlas's bands; 2.75 matched.
- The scene works out each point's spans from the screen's two directions, turned as the points
  are and laid along east and north, adding what the two reach. The span picks the level by the
  greater of longitude and latitude, so north of about 60 degrees the land reads coarser along the
  meridians than it needs to. Near the limb that costs nothing: there the latitude span is the
  greater anyway.
- The flicker was measured as the mean second difference over time of the dusk frames, around a
  ridge near the limb. Read at the level the points' spacing gives, it fell from 5.6 to 2.7 with the
  clouds hidden; half a level coarser, to 1.7; a whole level, to 1.1, but the ridges went soft. Half
  a level was kept: the spans are taken 1.4 times as wide as the points stand apart. With the clouds
  shown, 4.9 fell to 1.6.
- Two reads along the longer side of each point's ground, each at the level of half that side,
  kept a little more detail across the ridges for a fifth more of the land's time. The difference
  did not show in the renders, and was left out.
- Measured on the container, a frame of the land: at 1600 x 900, 3.9 ms of processor time became
  4.8 to 5.5; at 3436 x 2051, 9.3 became 10.6. The maps take 28 MB, against 25. Building them takes
  3.1 s on the 2 cores, of which the heights, unchanged, take 2.2; the levels add 0.1.

**The stylized land's edges are cut at the pixel** (2026-11-08). Oj, after the levels of detail:
"Great in realistic, shimmers in stylized". On the dusk frames with the clouds hidden, the same
measure around the ridge gave 0.92 in all, 0.27 without the tones of slope, 0.87 without the bands,
and 0.16 with the zones alone. At 3436 x 2051 the zones' edges stepped: they were cut at the points
and spread between them, so an edge sat midway between the two points it fell between and jumped a
whole step - 4 pixels there - as the Earth turned.

- Every stylized edge is softened by k_edgeSoftening of what its field changes over the pixel - the
  four points' change across and down, added - and no less than its fade where the field changes
  slowly. The bands took their softness from the slope over the depth, held at 0.2, which ran short
  toward the limb.
- The zones are cut at the pixel only where the points about 8 pixels do not all lie whole in the
  same zones. Each point keeps a key of the zones it lies in, -1 on an edge; comparing the three
  color channels instead cost 2 ms at 3436 x 2051.
- A pixel reads the point after its own across and the row of points below, so a point is marked
  needed from a whole step before it. At a step of 1 the row below gives the change down, and a
  band works out one more row of points there.
- With the edges softened the ridge measured 0.83. The measure counts every sharp edge that moves,
  so it falls little; the frames show the zones' steps gone at 3436 x 2051.
- Measured on the container, a frame of the stylized land: at 1600 x 900, 5.0 to 5.8 ms of
  processor time became 6.0 to 6.6; at 3436 x 2051, 14 to 15 became 16.5 to 17.3. Realistic came
  out bit for bit as before, at steps 1, 2 and 4.
- The stylized clouds' two tones still step toward the limb: their cover is cut at the pixel with
  a fixed fade, and the cloud maps are read at their finest.

**The clouds are read as fine as the ground a point stands for** (2026-11-08). Oj: "Do both, I
already know that draw rate dropped a bit (at least on GPU - both backends now show identical times,
and GPU was faster before), and there no much of it to spare". The two were the cloud maps' levels
of detail and the stylized tones softened by the cover's change over the pixel.

- CloudMap keeps 8 levels of bytes, each averaged 2 by 2 from the one before, and readCover takes
  the spans as readLand does. LandQuery became MapQuery in SceneHelpers, which both maps read.
- At the steps the clouds had - every pixel below a radius of 3200, every 4th above - the cloud pass
  cost twice as much at 800 x 600 and half again as much at 3436 x 2051. The spans cost little; the
  second level's reads and each read's level arithmetic took the rest. The spans' six divisions
  became two 12-bit reciprocals, which took 1.5 ms off at 3436 x 2051 and serve the land too.
- A cloud texel is twice as wide as the land's, 8 pixels at 2296 x 1198 and 12 at 3436 x 2051, so
  points every pixel or every 4th read the map far finer than it holds. The clouds are worked out at
  twice the land's step: every 2nd, 4th or 8th pixel. Cloud pass, processor time a frame, before and
  after: 800 x 600, 3.3 and 2.0 ms; 1600 x 900, 8.4 and 2.7; 2296 x 1198, 16 to 18 and 5.5; 3436 x
  2051, 7 to 9 and 8.5 to 9.5. The clouds soften toward the limb, and at 3436 x 2051 the finest
  wisps a little.
- At 3436 x 2051 writing the pixels takes 6 to 7 ms of the 8.5 and working out the points 1.8.
  Testing only the lanes of points the 8 pixels read, instead of all 8 lanes, changed little: the
  clouds cover most of those pixels.
- A stylized layer's 8 pixels take a whole tone without working out the change where the points
  about them, widened by the softest edge they allow, lie inside it. Edges that soften alike share
  one division, SoftEdge.
- Whole Satellite frames on the container, before and after: 1600 x 900, 13 to 16 ms and 10 to 12;
  2296 x 1198, 24 to 26 and 18 to 22; 3436 x 2051, 40 to 47 and 42 to 46; 800 x 600 about the same.

**The coasts are Natural Earth's, with a grain, and the towns follow the land** (2026-11-08). Oj:
"make the coastlines more jagged and curvy" and "place the towns like described", with "the cloud
beside Italy looks more like Italy that Italy itself". The coasts were 12 hand-drawn polygons, a
corner every 5 to 10 degrees. Of the mockups Oj picked Natural Earth's 1:110m outlines with a light
warp and grain.

- The data is Natural Earth's ne_110m_land, public domain. Kept: the outlines that reach north of 2
  degrees south and enclose at least 0.4 square degrees - 83 of land, 3,678 points, and the Caspian
  Sea, Natural Earth's one hole, 51. Land runs counterclockwise and the sea clockwise. The points
  are hundredths of a degree in int16, about 15 KB, in PathArt.EarthMap.NaturalEarth.cpp, made by a
  script outside the tree.
- The grain is the land map's own fractal noise on the unit sphere: east and north, 0.35 times 3
  octaves from frequency 5, seeds 11 and 12, plus 0.22 times 3 octaves from frequency 45, seeds 13
  and 14, east divided by the cosine of the latitude. The mockup cut the loops a fold makes, where
  an edge crosses one up to 120 points on, and found none at this strength; the code does not cut
  them. A stronger grain would need it.
- The Caspian is cut out wherever the land is: the coverage sums its opposite winding to 0, the flat
  fallback puts all the land's outlines in one path, whose nonzero rule the opposite-wound Caspian
  cuts, and the towns' grid counts crossings even-odd across all outlines.
- Building the coasts takes about 98 million instructions, 12 ms on one core: 84 million in
  landOutlines, most of them in the noise, and the rest in the first towns. In the constructor that
  held the app's start, as MillScene makes every scene at once, so the constructor starts it off the
  paint and the first frame takes it.
- The towns stand on a grid of quarter-degree cells from 85 degrees north to 10 south: land where a
  row's crossings put the cell's middle inside, and each cell's distance from the coast by two
  chamfer sweeps from the coasts' points. A site is drawn at random, as likely anywhere on the
  sphere from 10 south to 72 north, from seed 5001 on. On land, its weight is (1 - smoothstep(0.06,
  0.3, height)) x (1 - 0.92 smoothstep(0.4, 0.8, dryness)) x (1 - smoothstep(0.2, 0.8, tundra)) x
  (1 - 0.55 forest) x (0.22 + 0.78 exp(-distance / 2.5 degrees)), read from the broad relief for
  half a degree of ground, and a draw under the weight keeps it. 1200 towns take some 10,000 sites,
  read 8 at a time, inside the land map's build. Greenland's outline is the ice sheet, known by the
  middle of its points, and has no towns. By the weights alone it got 4 in its south, where the
  land map's ice plateau stops at 63 north and the ground lies low below the snowline. Until the
  map is built the towns stand anywhere on the land below 62 north, the ice sheet left out, as
  the old polygons' did.
- Per frame the coast went from 279 edges to about 10,500 in view. Each point keeps its direction
  fixed to the Earth, turned by one spin and one tip worked out once a frame, and the near side's
  points come out as directions' x and y, which one matrix takes to pixels. Turning each point from
  its longitude and latitude, with sines and cosines per point and per projection, took 0.75 ms on
  the paint thread; now 0.20, against 0.03 with the old polygons. Splitting it: turning 0.09 ms,
  the near side 0.08, the edges 0.04. Skipping outlines wholly behind would spare little, as
  Afro-Eurasia and the Americas never are. Walking the outline without a modulo per point took
  0.23 to 0.20.
- Each band of the land gets only the edges that reach into it, counted into one vector. Sweeping
  every edge in every band, the coverage cost 0.92 ms of processor time a frame at 1600 x 900 and
  2.65 at 3436 x 2051; banded 0.48 and 1.94, against 0.47 and 1.61 with the old polygons. Whole
  frames come out about even with the old polygons on the container's 2 cores.

**Most towns stand on the coastline** (2026-11-08). Oj, of the towns placed by the land map:
"Doesn't look like there more towns density on the coastlines". Measured: land within half a degree
of a coast held 2.2 times the average density of towns, and 2 to 3 degrees inland still the
average. The coast weight fell off over 2.5 degrees, and nearly all of Europe lies within 3 degrees
of a coast; with 1200 towns a view of Europe holds about 60, too few to trace a coast.

- A sharper weight alone - falling off over 0.35 degrees - put half of all towns within half a
  degree of a coast, 4.9 times the average, and still drew no coastline. 2400 or 3600 towns at that
  weight began to. Oj: "put more towns on the exact coastline".
- A coastline town is tried at a random point of an outline, picked by point, as the points stand
  about 0.1 degree apart, and moved 0.03 to 0.12 degrees of arc inland: to the left of the way the
  outline runs, which is the land for a coast and for the Caspian alike. It takes the land map's
  weight without the coast's, from seed 90001 on; sites outside 10 south to 72 north are tried
  again. Of the mockups - 1200 land towns plus 1200, 2400 or 4800 on the coastline, and 800 plus
  4800 - Oj picked 1200 plus 4800.
- With the old share of glows, 18 percent above a brightness of 0.82, the extra glows ran together
  into blobs that hid the coast. A town glows above 0.964, about 220 of 6000, as many as before.
- Each town keeps its direction fixed to the Earth and is turned and projected as the coasts are.
  City lights a frame on the container, 1200 towns before against 6000 now: 2296 x 1198, 0.29 and
  0.60 to 0.65 ms; 3436 x 2051, 0.41 and 0.94 to 1.02. Turning each town from its longitude and
  latitude, as the mockup did, cost 0.3 ms more; the rest is drawing the lights in view.

**In the shadow the craft keeps 35 percent of its daylight color**, and the panels' backs carry
the ribs between the cells and a spar along the boom. The panels turn about once a cycle with the
Sun, so through the shadow they show their backs, which were one flat gray (Oj, 2026-11-07, "one
solid gray"). The stars' daylight brightness was set to 65 percent after comparing renders.
Earth's star field draws at full opacity throughout the orbit as of 2026-11-21.

**The orbit crosses the whole globe and never comes round** (2026-11-08). Oj: "change the orbit so
it crosses various areas", then "I want antarctica and Australia and New Zeeland and India,
everything", and picked a polar orbit with north turning, the ground flowing across the screen as
before.

- The land map, the outlines and the towns reach the south. The map runs from pole to pole, 2048
  rows of relief, with 24 more ranges, 4 more plateaus, 17 more dry regions and a dome of ice over
  Antarctica. The outlines are all of Natural Earth's of at least 0.4 square degrees, Antarctica's
  with its edge along the pole, and the grain's east step is divided by the cosine of the latitude
  held at no less than 0.1, as that outline reaches the pole. The towns are tried from 56 south, on
  a grid to 58 south. Map: 53.4 MB against 26.7, 3.8 s against 1.9 on the container's 2 cores, about
  7 s of processor time. Outlines: 16.5 ms against 13.
- The orbit is modeled among the stars: the satellite at (0, sin u, cos u), the orbit's axis along
  x, the frame's across, up and toward worked out from u and the 36 degrees the view looks back,
  then turned into the spin, tip and tilt the per-pixel code already took. The Sun stands at 35
  degrees round from the equator crossing and 10 north. Its direction is handed over in the untilted
  frame; the first try handed it over in the screen's and lit the wrong side.
- A coverage simulation over twenty regions first fitted the orbit into the cycle: 4 orbits and 3
  turns of the Earth in 720 seconds, which slid the ground 37 degrees off the track at the equator.
  Free of the cycle, the Earth turns once in 3 + phi orbits. Of the ratios tried, from 1/phi^2 to
  1/(7 + 1/phi) turns of the Earth an orbit, all with small partial quotients, 1/(4 + 1/phi) showed
  every region by day soonest - within 14 minutes, the longest wait about 27 - and slides the ground
  12 degrees.
- The stars drift 0.2 frame widths an orbit, against 2 in the first mockup (Oj, "The sky much
  slower"). The cycle is back at 240 seconds and k_lively at 6.
- A frame on the container at 1280 x 720 averages 6.2 to 7.0 ms against 6.4 to 6.9 before, at 2560 x
  1440 25.1 to 28.2 against 27.2 to 28.7. At 160 x 90, with the map built, 1.11 to 1.22 ms against
  0.98 to 1.05 with the old map under the same scene code - the land's stage, from the outlines' 25
  percent more points. Timed while the map was still building, the frames ran 0.5 ms slower: the
  first runs waited 5 s, and the map takes 3.8.

**The globe drags and zooms** (2026-11-08). Oj picked grab the ground for the drag, zoom by altitude
for the wheel, a glide then the orbit on after a let-go, and for the satellite at the top: "shrink
and move".

- The first drag solved the two moves the polar orbit allows - along the orbit, and the Earth's turn
  under it - for the ground under a point held in the view, damped by (0.05 R) squared. Over a pole
  the Earth's turn only spins the ground about it, and Oj: "Vertical drag from a pole refuses to
  move that pole and only rotates the globe around. The poles shouldn't affect the drag behavior at
  all". The drag is now a turn of the orbit as a whole, among the stars: the ground under the held
  point - the frame's middle at 72 percent of its height low down, the globe's middle with the whole
  globe in view - turns onto where the drag takes it, about the axis square to both, as a trackball
  turns. The view keeps following its orbit, so the ground still flows across the screen afterwards,
  along the turned orbit, and the Sun keeps its place among the stars. A turn of the Earth itself
  was the other way: it would have tipped the Earth's axis toward or away from the Sun. With time
  held still the held ground moved 20 pixels a frame for a drag of 20 and 10 for 10 at the lowest
  view, and 4 for 4 a frame with the whole globe in view while a pole crossed the middle.
- The view's angles were worked out from the polar orbit's own formulas; they are now read from
  where the Earth's axes stand in the view (ViewAngles::Of), which gives the same rotation for any
  orbit - checked in double precision against the old formulas over 2000 random views - and holds
  looking straight down the Earth's axis, where any tilt does and the spin makes up for it. The
  clouds leaned by an offset to that tip, which would jump there as the tilt does; each layer now
  leans by a turn fixed to the Earth. Frames while a pole crossed the middle changed by at most 2.67
  against 2.11 on average, and after drags, with time running on, by at most 0.21 to 0.65 in three
  runs, under twice their means.
- The night was one linear gradient through a straight line fitted to the terminator at two rows of
  the frame, true enough on the small cap of the lowest view and wrong for a whole globe, where the
  terminator is half an ellipse. It is now worked out per pixel from the sunlight on the sphere, 8
  at a time, the bands laid in like the land's; a pixel by the limb fades over a pixel as the bands
  pass any clip. The clouds read the same depth per pixel in place of their position along the old
  gradient, and the city lights the sunlight on each town. At the lowest view a dusk with the Sun
  behind the Earth turned darker toward the frame's sides, where the straight line had lit the land:
  shown to Oj side by side, "It's alright".
- The atmosphere was colored by the limb point above each x across the frame. On the limb the
  sunlight is linear in the screen's position - the limb faces square to the view - so one gradient
  along the Sun's way across the screen colors the whole ring exactly, 41 stops from one side to
  the other.
- The stylized snow edge was held at no less than 0.12 and the bands passed over below 0.08. The
  floor never mattered in the north, where the snowline stays above 0.19, but it left Antarctica's
  low coastal ice green in the stylized look while the realistic look showed it white. The floor is
  gone, and 8 pixels below the lowest band still get the snow where the snow edge lies under them.
- The view leans back 36 degrees at the lowest and 1 at the highest, not 0: at 0 the view looks down
  the Earth's axis over a pole, where the spin and the tilt of OnOrbit are undefined. Crossing a
  pole with the whole globe in view, the largest change from one frame to the next was 0.36 against
  0.22 on average.
- A frame on the container at the lowest altitude: 1280 x 720 6.2 to 7.0 ms against 6.6 to 7.1
  before, 2560 x 1440 21.5 against 21.9 to 23.1. Halfway up, 9.9 and 33 ms: more of the
  globe in view, the land at finer steps on the smaller globe, and the space and the ocean drawn
  live. With the whole globe in view, 7.4 and 26.

**The clouds at night are moonlit** (Oj, 2026-11-08, "Make the clouds at night brighter"). Deep in
the night they kept a tenth of their color, the rest the night's near black, so they all but
vanished. Of the options rendered at five views - a third of their color (A), half (B), and A's
brightness drawn toward a blue-gray (C) - Oj picked C: each night stop's color is drawn toward
MoonlitCloud by the night's own opacity before it is mixed into the clouds', so deep in the night a
cloud stands at about (88, 100, 124). The picked renders and the code's match pixel for pixel.

**The sea shows its depth** (2026-11-08). Oj asked for a "Depth map" and picked the ocean's depth,
from real bathymetry. The sea had been one gradient from the haze at the limb to the deep blue,
which stays until the map is built.

- The data is Natural Earth's 1:10m bathymetry: of its twelve layers, the contours at 200, 1000,
  2000, 4000, 6000 and 8000 meters. Each layer is unioned, simplified by 0.12 to 0.3 degrees, rid of
  rings under 0.05 to 0.5 square degrees and rounded to tenths of a degree as int16: 1003 rings and
  25,668 points. The data file grows from 76 KB of source to 413 KB, and the binary by about 140 KB
  with the code. Oj kept that detail over a coarser half.
- The levels are rasterized into the cover's 2048 by 1024 by where the rings' edges cross each row
  of texel centers, each texel taking the deepest level that holds it, counted evenly from 0 to 1,
  and blurred by three box passes of 5 texels. The depth rides in the cover's fourth byte, which was
  unused, so the map's memory stays at 53.4 MB; the build takes 3.77 to 3.85 s against 3.73 to 3.83
  on the container's 2 cores.
- The first blur ran 2 texels each way across every row, which near a pole covers almost no ground:
  the depth read round the pole an eighth of a degree out still varied by 15 percent of its range,
  and an orthographic view over the Arctic showed spokes from the pole. Across, the box now reaches
  as far over the ground as up - 2 texels over the cosine of the latitude, up to half the row -
  sliding along the row; there it varies by 3 percent, and the spokes are gone.
- The sea pass reads the depths at points twice as far apart as the land's and spreads them per
  pixel. Realistic looks the color up in 256 shades between six colors; the haze toward the limb
  repeats the old gradient's, from 0.55 of the radius out. The stylized look cut its five tones in a
  table as well, each edge 0.01 wide; after the mockup, the edges took the land's rule, softened by
  k_edgeSoftening of what the depth changes over the pixel, so they do not step from pixel to pixel
  at the whole globe. The approved realistic frames came out the same to within 1 of 255.
- A frame at 2560 by 1440 on the container, before against now, realistic: 19.9 to 24.0 ms against
  21.5 to 23.9 at the lowest view, 26.6 to 29.8 against 26.6 to 29.6 halfway up, 25.4 to 31.8
  against 25.8 to 28.8 with the whole globe; stylized, 20.5 to 21.2 against 21.0 to 21.8, 24.7 to
  27.6 against 25.9 to 28.3, 24.5 to 24.9 against 26.1 to 27.3. The other scenes render byte for
  byte as before in both looks.

**One haze for the land and the sea** (2026-11-08). Oj, with a recording of a zoom: "Why is color
getting washed out as you zoom in?" The sea alone paled toward the limb's blue from 0.55 of the
globe's radius out, the old gradient ocean's haze carried over into the sea's depth. Low down the
frame shows only the globe's outer ring - the bottom of a 16:9 frame at the lowest view lies at 0.73
of the radius, of his 2354 x 1898 frame at 0.61 - so the whole sea was about half veiled, beside
land with no haze. At the lowest view the sea's mean color measured (62, 126, 195) at a saturation
of 0.68, and (34, 84, 147) at 0.78 with the haze off. Shown a haze by the air looked through on the
sea alone, and no haze on the sea, Oj: "What I don't like is the "sea alone" part. Any applied hazes
should base on Relief number not on a name".

- The haze is one function of the air looked through past the air straight down, 1 over the facing
  less 1, times the air left above the height, e to the minus 1.1 times it, taken as 1 / (1 + x +
  x^2/2 + x^3/6). It veils a share x / (x + 7) toward the haze's color, the old limb blue. The land
  takes it per point, from the facing and the height its look draws, and spreads it with the color;
  the sea per pixel, at height 0. Air thinning as at a scale height of 8 km puts a third of it over
  the Himalaya's crest at 8.8 km.
- The clouds keep their fade at the limb by how far they face the viewer, which hides the shells'
  rim; they take no haze color. The gradient drawn before the map is built keeps its own haze from
  the limb.
- Frames at 2560 x 1440 on the container, before against now: 27.8 and 28.4 ms against 29.5 and 28.3
  at the lowest view, 30.5 and 34.0 against 34.0 and 31.3 halfway, 35.5 and 32.5 against 31.2 and
  31.9 with the whole globe - within the noise.
- Greener shelf colors were rendered the same evening, from a touch of green to teal; no pick, and
  the shelf keeps its blue.

**The realistic shelves are as light as the land** (2026-11-08). With the haze no longer paling the
sea low down, Oj, with a screenshot of a shallow bay: "Sea beside coastline is glowing like a sorrow
eye". Measured on it, the shelf sea stood at a luma of about 130, flat, against 91 to 110 for the
land about it and 98 for the deep sea. Of three ramps rendered over four shelf seas - a darker blue,
a darker greenish, and one near the deep sea - Oj picked the greenish: SeaShelf 0x1E6880, SeaSlope
0x185C8C, SeaRise 0x13508F, SeaRidge 0x0F4689, with OceanDeep and SeaTrench as they were. The
shelf's luma is about 90. The stylized look keeps its light, map-like shelves.

**The realistic grassland is a step darker** (2026-11-08). Right after the shelves, Oj, with a
screenshot of a coast where forest gives way to grassland: "Here's the opposite, at the right half
of the coastline the land is glowing". Measured on it, the grass by the coast stood at a luma of
about 135 against about 85 for the sea beside it and 88 for the forest; there was no light fringe at
the coast, only the color. Grass was luma 128 and GrassLight 141, about as light as the old shelf
blue. Of a step darker and darker still, near the forest, Oj picked the step: Grass 0x507B38 (luma
109), GrassLight 0x61853F (121), Steppe 0x929355. The forest, the tundra, the sand, the rock and the
snow are as they were.

**The realistic desert is a step darker** (2026-11-09). Oj, with a screenshot of Baja California and
its gulf: "Calm down that land". Measured on it, the desert stood at a luma of 157 to 170 against 93
for the gulf's shallow water and about 107 for the green land; Sand was luma 169 and SandLight 194.
Of a step darker, two steps, and two steps grayer, Oj picked the step: Sand 0xAB8D5C (luma 144),
SandLight 0xBBA377 (165). The steppe keeps the color it took with the grassland.

**The land and the sea are moonlit at night** (2026-11-09). Oj: "brighter water and land colors at
night". Deep in the night the ground kept a tenth of its color under the night's near black. Shown
a quarter of it, two fifths, and a quarter drawn toward a moonlit blue, Oj: "mock moonlight with and
without a shares of a quarter - a quarter", read as a quarter of the ground's color without
moonlight and with a quarter of moonlight; then "with moonlight but darker that with a quarter", a
sixth and an eighth of moonlight; "Darker still", the ground and the moonlight lowered together;
"less ground", the moonlight held at an eighth and the ground at a sixth, an eighth or a tenth. Oj
picked a tenth: the ground's share is as it was, and each stop of the night over the ground is drawn
toward the moonlight by 0.125 / 0.9, so deep in the night, at 0.9 of opacity, the moonlight is an
eighth of the view. The moonlight is the color the night clouds already take, renamed from
MoonlitCloud to Moonlight; the clouds are unchanged, and the stylized look takes the same night.

**The globe holds still while the viewer has it** (2026-11-09). Oj picked 5 seconds after the last
touch, with the motion easing back over 2. The scene keeps how long the globe has stood still, in
its own time, and its motion - the orbit, the Earth's turn, the sky's drift, the panels' turn, the
clouds' drift - runs that far behind the scene's time; the hovering, the blinking and the twinkling
run on the scene's time as before. A frame after a touch counts the time since the frame before as
still whole. After the last touch the stillness grows by the integral of 1 less the smooth step
between the frames, so it comes out the same however far apart the frames fall, and the motion eases
in with no jump in place or speed. Untouched, the stillness is 0 and every frame is bit for bit the
one before the change, which the harness confirmed at three times and for all the other scenes.

Measured in the harness at 320 x 180, 30 frames a second, as the mean change of the ground's pixels
from one frame to the next, second by second - before against now: a wheel at 0 s, 0.72 to 0.79
after the zoom against 0.00 from 1 to 5 s, 0.02 and 0.42 easing, 0.84 to 0.88 after; a press held
from 0 to 3 s, 0.00 to 8 s, 0.18 and 0.75 easing, 0.93 after; a drag for 1 s and its glide, 0.00
from 3 to 7 s after the glide stopped, 0.26 and 0.66 easing. The harness's view script gained "t0 t1
hold" and calls holdView on its drags as the panel does.

**The scene is the Earth** (Oj, 2026-11-09, "Rename Satellite to Earth, make realistic by default,
swap settings buttons to radiobuttons"). Oj picked the rename everywhere - the shown name, the
class, the files, the module, the project's items, the colors' namespace and the footnote's section
- with the craft still the satellite: SatelliteSprite, drawSatellite and the satellite in the scene
keep their names. The showcase picks Realistic when no pick is kept. Of the pickers on the Scene
page, only the look became radio buttons; Oj: "Only Look - Scenes will turn into tiles later".

**The lower two layers of cloud stand higher** (Oj, 2026-11-09, "there are 3 layers of clouds -
elevate the lowest two"). They stood 0.6 and 1.1 hundredths of the radius up, under the drawn
Himalaya's 1.4. The globe is drawn as from far away, so a layer's height only moves it out from the
center by its height times the distance: raised to 1.3 and 1.55, the clouds moved about 5 pixels at
the lowest view in 960 x 540, and fewer than a tenth of the pixels changed. Of evenly spaced (1.0,
1.4, 1.8) and both above the ranges (1.3, 1.55), Oj picked the evenly spaced, worried that the
artifacts the rim fade answers might come back. They do not: each layer fades by how far its own
sphere faces the viewer, so its fade moves out with it. With the whole globe turning at full speed
at 1280 x 720, the pixels at the rim that jumped by more than 40 from one frame to the next were
0.055 percent on average and at most 0.119 before, and 0.055 and 0.121 raised; at 2560 x 1440 the
rim looked the same. Shadows cast by the clouds, and letting the layers reach the rim, were offered
as what would show the height; not taken.

**The clouds drift steadily east** (Oj, 2026-11-09, "Legible Earth clouds drifting"). The sine's
drift was too slow to see: at most 0.04, 0.06 and 0.15 degrees a second, turning back every two
minutes, while the ground slides under the view at about 1.7 to 2 degrees a second - 3 to 10 pixels
a second against about 115 in a 3436-pixel-wide window. The orbit has run on through the cycles
since SceneTime, so the drift no longer has to come round. Mockups, as 2 x 2 videos at real speed
against the sine (low realistic, low stylized, whole globe): A steady east at 0.2, 0.3 and 0.45
degrees a second, B twice as fast, C wind belts - west near the equator, east in the middle
latitudes, west near the poles - each layer read twice from its map at two ages 80 seconds apart and
faded between them, clouds shrinking out of one and growing into the other by the share of the
cloudy area each keeps, so the belts never shear the clouds into streaks. Oj picked A, then B: 0.4,
0.6 and 0.9 degrees a second, about a quarter to a half of the ground's own pace.

Each layer turns about its own axis by `driftPerSecond` times the scene's seconds. A positive turn
carries the map toward greater longitudes, the way the Earth turns, so the clouds go east. The angle
is the fraction of a turn, taken in double from the seconds, as the orbit's is. Frames match the B
mockup within 1 level at 20, 675 and 200,000 seconds in both looks; across the cycle's seam and each
layer's whole turn the frame-to-frame change rises only where the satellite's lights blink. The cost
is unchanged: the same turn, steady instead of a sine.

**The clouds drift on while the globe is held** (Oj, 2026-11-09, "Does the drifts stops when the
user in control - it shouldn't?"). The drift first ran on the globe's seconds - the scene's time
less the time the globe had stood still - and stopped with the globe: in the harness, with the
globe held after a wheel notch, fewer than 300 pixels below the satellite changed between 1 and 4
seconds, all of them twinkling lights. It runs on the scene's time now, as the hovering and the
blinking do, so the clouds cross the held ground. Untouched, the globe's time and the scene's are
the same, and the frames are bit for bit B's.

**The view starts four notches up, and is kept across runs** (Oj, 2026-11-09, with a screenshot at
3836 x 1971: "Make this zoom default. Remember zoom, position and orbit"). The screenshot's limb,
fitted as a circle through 29 points, stands at center 1700, 2850 with radius 2261, against 1688,
2814 and 2215 at altitude 0.4 - the atmosphere's glow widens the fitted one - and the satellite's
place, 0.73 and 0.21 of the frame, is 0.4's within its hover; View::altitude starts there.

What is kept: the altitude, View::orbitTurn as an axis and an angle in degrees, read through the
rotation's quaternion, and the orbits of the last frame. Restoring moves View::orbitsAhead by the
stored orbits less the last frame's - none drawn yet, the start's 0 - and the orbit, the Earth's
turn, the sky's drift and the panels' turn all run from the orbits. The clouds' drift and the
twinkling run on the scene's time, which starts over. Dom keeps no double, so Orbits is a float,
written to 6 decimals: about a quarter of a thousandth of an orbit at 2000 orbits, some 100 hours
flown.

Measured in the harness through a config file in the showcase's format: a scene dragged and zoomed
at the start and drawn to 3600 seconds - the clouds' three layers and the 240-second cycle all come
round there - stored, read back into a fresh scene drawn at 0, at 960 x 540: 4,102 pixels differ,
by at most 2. At 3436 x 2051 on 2 cores the default view draws in 49-50 ms against 31-33 at the
lowest: below a globe radius of 3200 pixels the land and the clouds are worked out at every 2nd
pixel rather than every 4th, and the space is drawn live.

**The Earth turns either way** (Oj, 2026-11-09, the Turn choice, Eastward or Westward). The Earth's
turns were the orbits over 3 + phi; they are now m_earthTurnsAhead plus or minus that, by the way it
turns. A change of way moves m_earthTurnsAhead so the turns at the last frame's orbits are the same
either way, so the Earth turns on from where it stood, with no jump. The turns no longer follow from
the orbits alone, so the view keeps them as EarthTurns beside Turn, and restoring moves
m_earthTurnsAhead so the stored orbits give the stored turns. Eastward with nothing stored, the
turns are the orbits' quotient exactly, and the frames are bit for bit those before (three times,
both looks). Switched westward at 10 seconds into a run at the whole globe, the step from one frame
to the next stays at 0.17 through the switch and the frames then part from the eastward run's
steadily; through a config file, a run switched at 1800 seconds and stored at 3600 restores within
2 levels, 3,597 pixels.

**The let-go decides how the satellite flies on** (Oj, 2026-11-09, "Remember which way the
satellite is flying. The decision is made when the user releases the mouse button. if the globe is
still at that moment hang the satellite still over the selected point - only day and night will
change. if the globe was moving - change the orbit and continue move in that direction"). Of the
picture rolling so the new track runs across it, and the track running the way the fling went, Oj
picked the second; of the fling's pace and the orbit's, the orbit's; of the 5-second hold after the
release and deciding at once, at once - the wheel keeps its hold.

- **The track angle** turns the view about the vertical under it, in the leaning view's own axes
  (0, sin b, cos b), b the lean back: orbitAxesAt takes it after the lean, so the horizon stays at
  the top. At 0 the rotation is exactly the identity, and the frames are bit for bit those before.
- **A fling re-anchors the orbit on the picture as it stands**: orbitTurn becomes the view's axes
  times the inverse of orbitAxesAt at the shown orbits and the new angle, so the next frame is the
  one before, and the satellite flies on from it. The angle is solved, not searched: the held
  point's motion across the view is the orbit's part, which turns with the angle (a cos + b sin of
  two motions worked out at 0 and a quarter turn), plus the Earth's turn's part, which does not;
  the angle at which the sum lies along the pointer's way is the root of a cos + b sin + c = 0 with
  the larger motion along it.
- **Hanging, the view turns with the Earth**: the view's axes are the Earth's turned axes times
  hangingCamera times the lean, so where the Earth's axes stand in the view does not change, and the
  Sun moves across it. A drag while hanging turns hangingCamera by the drag's turn carried through
  the lean.
- **The orbits stand still while it hangs**, with the sky's drift and the panels' turn, so the
  Earth's turns could no longer be read off the orbits: they are now the globe's time, counted in
  orbits, over 3 + phi, which is the same number as before while nothing has hung (the frames are
  bit for bit those before).
- **Drags no longer touch the view**, as the host's glide reaches the scene as drags after the
  let-go and would have held the globe 5 seconds; a press holds it through holdView, and the wheel
  still touches.

Measured in the harness at 960 x 540, from the default view: let go still at 30 seconds, an ice
crop by the held point moved at most 0.11 pixels over the next 57 seconds while the night crossed
the frame. Flung at 300 pixels a second in eight directions, the ground at the held point moved at
0.1, 45.3, 90.8, 134.7, -179.9, -135.6, -90.2 and -42.9 degrees against 0, 45, 90, 135, 180, -135,
-90 and -45, measured half a second after the release. Dragged while hanging by (60, -30) and
(-50, 40) pixels, the ground there moved (60.5, -31.1) and (-49.4, 39.5). Through a config file a
run flung at 900 seconds, switched westward at 1800, and then hung or flung again at 2700 and stored
at 3600 restores within 1 and 2 levels.

**The realistic coast is blurred as much as the land is** (Oj, 2026-11-09, "I got what's wrong with
the coast lines. That's not the colors at all. They are too sharp. The terrain itself has lower
resolution and is blurred, but the coastlines are razor-blade sharp"). Each edge was measured as
its contrast over its steepest slope along its normal, on frames of 2296 x 1198 without clouds; on
the same probe an unblurred edge of 1 pixel reads 1.4, and a Gaussian blur of spread 1 pixel reads
2.7, of 2 pixels 5.2. The coast read 1.5 to 1.7 at every altitude. The land's own steps read 2.5 to
3.8 at their sharpest tenth and 3.7 to 4.7 at their middle four notches up, 2.2 to 3.5 and 3.4 to
5.2 at the lowest, and 1.6 to 1.8 and 1.9 to 2.4 with the whole globe in view. The land is worked
out at points a step apart and read 1.4 steps wide, which blurs it by about a step over the square
root of 2; the coast was cut at the pixel. Mockups blurred the coast by half a step, 0.71 and a
whole step; Oj picked half a step, for the realistic look alone. The stylized look cuts its zones at
the pixel, and a soft coast stood alone among them.

- **The coverage is worked out for the band and the blur's reach beyond it** - 3 spreads, rounded
  up - on every side, each band taking the edges of that many rows above and below, and is then
  blurred across and down. Against one Gaussian over the whole frame's coverage it is within 0.84
  of a level away from the limb and the frame's edges, so the bands leave no seams.
- **Only the groups of 8 pixels the blur changes are worked out.** coverBand reports each group as
  clear, whole or partly covered, and a group whose blur reads only groups of one clear or whole
  cover takes that cover; unevenGroups finds the rest 32 groups at a time from the covers' bytes.
  Blurring every group cost 8 ms of processor time a frame at 3436 x 2051 on the container, against
  3 for the coverage unblurred; this costs 3.5.
- **The loops along the rim are closed past the sphere**, the blur's reach and a pixel out, and the
  limb is cut by the sphere's own coverage, as the sea's is. Closed at the rim, the blur would fade
  the land into the sea along the limb. The first mockup closed them past it without the cut, and
  the land showed haze-blue past the night side's limb.
- Measured on the container (2 cores), the land bands' processor time a frame: at 3436 x 2051, 22 to
  26 ms became 29 to 30 four notches up and 17.7 became 22.1 at the lowest; at 2296 x 1198, 10.9
  became 12.9. Besides the blur itself, the land's points are worked out past the coast as far as
  the blur reaches.
- The frames match the picked mockup within 11 levels, on pixels of the limb where a coast crosses
  it; the stylized look is bit for bit as before. The measured coast now reads 2.9 to 3.2 below the
  whole globe and 2.2 to 2.5 with it in view.

**A double click moves the Sun a quarter of the way round** (Oj, 2026-11-09, "double click to
advance day/night cycle"). Of moving the Sun round the Earth's axis and moving the time on, Oj
picked the Sun, as the time would carry a flying satellite over other ground; of half a day swept,
a quarter swept and half a day at once, a quarter swept. The Sun stands at k_sunAround plus its
turns, and the Earth's turn moves a point fixed to it the same way round, so the Sun goes back a
quarter for an eastward Earth and on a quarter for a westward one. The glide is the wheel's: two
thirds of the way in 0.25 seconds of the scene's time, and drawn at the end once within 0.0005
turns of it. stillSecondsAt was split into secondsSinceLastFrame and stillSecondsAfter, so the hold
and the glide read one frame time.

Checked in the container harness, at 960 x 540: frames without a double click are bit for bit those
of b800cba, flying and hanging, in both looks. Hanging at 300 seconds, a double click lights the
ground after a second as 207.8 more seconds of the Earth's turn light it, a quarter of its 831,
for either way of turning; the clouds stand apart, as they drift on the scene's time.

**The towns stand at least 0.2 degrees apart** (Oj, 2026-11-09, "Many still overlap", with a
screenshot of the Black Sea at night, once pseudoRandom kept its whole fraction). Placed at random,
a third of the 7300 towns had another within 0.1 degree, and about 4000 touched another four
notches up at 3436 x 2051. Of a least spacing of 0.15, 0.2 and 0.25 degrees, in mockups of the
scene's own towns, Oj picked 0.2, and glowing towns kept 1.5 degrees apart: 44 glows stood within a
degree of another, and the 221 glows became 194.

- A site too near a town already placed is tried again, so the counts stand. At 0.3 degrees the
  7300 never all found room and the build never ended; 0.25 placed them. To watch: a larger
  spacing, more towns or lighter weights can run past that, and nothing ends the loop.
- The towns placed are kept by their cell of the towns' grid, and a site is held against the cells
  townCellsNear gives: a row either side, and up to 3 columns either side at 72 degrees. It places
  the same towns as holding each site against every town placed.
- At 0.2 degrees about 700 towns still touch another four notches up, and none at the scale of
  Oj's screenshot. With the whole globe in view about 4100 touch, as the lights shrink by the
  square root of the globe's size; left as it is for now (Oj).
- The towns spread evenly before the land's map is built are not spaced.

**The globe is one picture a frame** (Oj, 2026-11-11, "Earth performance is not great", with a
CPU profile of the Direct2D backend at bc12a5c). The profile put the paint thread at 93 % of a core
and about 43 frames a second, 22 ms a frame: 8.2 ms uploading the sea's, the land's, the night's and
the clouds' bands (CopyFromMemory, four fifths of it in the display driver), about 7 in the
atmosphere's three soft edges at 2.2 each, 2 in the city lights and 4.1 with the night side in
view - 1.4 of it a radial brush made for each glowing town - and 2.6 in its own share of the bands.
The 24 helper threads stood at 7 % each. Of one picture, the two largest costs alone and the
backend alone, Oj picked one picture, delivered with a sheet.

- **Direct2D puts a soft edge's blur off until the next flush**, so the profile shows two of the
  three under the next ring's SetTarget and the third under EndDraw, on one call path inside
  d2d1.dll; drawAtmosphere alone reads 4.9 of the 7 ms. What a blur's 2.2 ms go on inside Direct2D
  was not seen, as its symbols could not be loaded.
- **The night's bands were uploaded whole on the day side too**, as each spans the sphere whatever
  it holds.
- **Each band takes its layers in turn**: a layer's rows are worked out into the band's spare
  bitmap by the rasterizers as they stood, and laid over the band's by compositeSurface. Clearing
  the band and laying the four layers over it costs 8 of 75 ms of processor time a frame at
  3436 x 2051 on the container, the lights 0.13 and the atmosphere 1.7.
- **The sea writes into the band itself** (2026-11-19). It is the first layer, over a band cleared
  to nothing, so a layer of its own carried the same bytes twice: its rows now go where they lie in
  the band's bitmap, and the pass that laid them over the band is gone. At 3840 x 2160 the globe's
  26.5 ms a frame headless fell to 25.8, and the frame came out the same bit for bit. The land and
  the clouds keep a layer of their own: each is laid over what stands below it, which premultiplied
  rows cannot do where they are written - and the land's rows are also what the lights read their
  cover from.
- **The bands start a whole number of 8 pixels down the canvas**, the most any layer's points stand
  apart, so a layer's rows in a band start on its own points' rows. A band keeps the rows from the
  frame's first on and the columns its outline covers within the frame, so nothing is drawn past
  the frame. Drawn apart, a layer's first row and column reached up to a step past it.
- **The disc's clip is not needed.** The land ends at the limb on its own: the stylized coast's
  loops are closed along the rim, inside the circle, and the realistic coast is cut by the sphere's
  coverage. The glows and the lights are cut by heldByDisc, the limb's own coverage.
- **A town's light is a true disc.** Through the path rasterizer a small dot was a polygon, a
  diamond at the smallest, as a quarter circle flattens to a chord or two at half a pixel's
  tolerance, where Direct2D filled circles. A disc softened over a pixel at its edge lays its area
  and a twelfth of a pixel over, so areaShareOf scales its opacity to the light its area holds.
- **The atmosphere's shades are the gradient the CPU backend made of the 41 stops**: 257 shades,
  each between its two stops, at each ring's strength. A pixel's nearness to a ring is measured
  from the circle itself, where the path rasterizer measured from the circle's chords, up to half
  a pixel inside it. Direct2D's blur gave each ring a bell where this gives it the even ramp.
- **Until the land's map is built** the ocean and the flat land are drawn as paths, the land under
  a clip of its own, and the picture - the night, the lights, the clouds, the air - lies over them.
- Measured on the container (2 cores, CPU backend, median of 20 frames): at 3436 x 2051, four
  notches up 60 to 67 ms became 49 to 57, at the lowest 40.5 became 32.4 to 34.7, with the whole
  globe 65 to 67 became 52 to 53; at 1600 x 900, 21.1 to 22.3 became 17.7 to 20.1. Direct2D was
  not built or timed here. By the profile's parts a frame there is estimated at about 8 ms of the
  paint thread: one upload at 2.7, the bands at about 3, the rest 2.
- Against bc12a5c on the CPU backend: space is bit for bit the same, and the ground within 2 levels
  by day; the towns' dots differ along their edges, as discs differ from polygons; the limb is
  within 41 levels below the whole globe and 58 with it in view, a level on average, where the
  chords stood off the circle. Frames under an inset and a scale of 1.37 differ the same way
  inside the frame. Two runs give the same frames bit for bit.
- Sheet "Earth one picture - before and after.png" in Claude Output\MillScene Scenes\Earth Speed.
- To watch: the ocean's layer is still prepared once the land's map is built, and on the CPU
  backend keeps its pixels unused. A paint of a part of the scene works the whole picture out, as
  the picture is cut to the canvas and not to its clip box.

**The towns' lights are tiny lights gathered into sprawls** (Oj, 2026-11-12, "The Night Sprawls -
they are sleep at day and shine at night. They are love coastlines but hate water. They are
spreading their glowing tentacles along the coast lines and into the land but never into the water.
They are vary in size and tentacles number."). A first round of mockups drew each town's arms as
vector tentacles, beaded or glowing, along the coast and inland. Oj: "Those don't look natural to
me", with two night photographs from orbit, and "They are made of billions tiny lights clenching
together, but straightforward processing such amount is unreal, so shortcuts yet have to be
invented". Of a second round, tiny lights scattered per pixel from a map of light, Oj: "That looks
great to me". He picked the lights switching on one by one at dusk, the densest first, and the tiny
lights in both looks in place of the towns' dots.

- **Each pixel scatters its lights out of a map of light.** NightLights keeps the light a pixel of
  each piece of ground gathers, and each pixel reads it through cells fixed to the Earth, about 2
  pixels across, at the two levels nearest that, each cell holding a light by the chance the map
  gives it. The cost goes by the pixels in view, whatever number of lights the ground stands for,
  and the lights hold still as the ground moves.
- **The map keeps the light per pixel**, so a pixel's mean light holds at any altitude and the level
  of the cells only sets how finely it is scattered. A cell's chance is that light times the cell's
  area in pixels, over a tent's volume and a light's mean brightness; past a chance of 1 the light
  grows brighter instead.
- **The build is the mockup's**: the 7300 towns of townsBy as stars - a blot at the middle and 2 +
  18 size rays - with villages about them, the first round's arms as spokes, corridors to the two
  nearest towns within 1.6 degrees, about 127,000 villages over the land by the map's town weight
  and the towns' nearness squared, noise clumping it at 0.4, 0.15 and 0.06 degrees, and the land
  grid cutting it at the water. A town's size is its draw squared, and the glowing towns and
  k_leastGlowSpacing went: the glow is the map's light gathered from its coarser levels. HashRandom
  stands in for the standard engines and distributions, so every compiler builds the same lights.
- **The map is kept in bytes in sparse tiles.** The mockup's floats, 9000 by 3625 with their levels,
  came to about 130 MB. A byte holds the cube root of the light's share of k_brightestLight, which
  keeps the faint rural light in fine steps, and the 16 by 16 tiles with no light share one. The map
  takes about 6 MB. At a k_brightestLight of 8 the cores clipped and the glow came out weaker than
  the mockup's; at 64 a view of Europe matched the mockup's mean within a percent, 36.71 against
  36.94.
- **The lights come on between a sunlight of -0.01 and -0.08**, where the dots came on by -0.06, so
  the switching on one by one spreads over more of the dusk.
- **What a frame costs**, against c772ab4 on the container: 2 cores, the CPU backend, the median of
  40 frames, two runs each. The towns' dots took about a millisecond, so the rest is the lights'.
- At 3436 x 2051: Europe four notches up at midnight 47.1 ms became 79.7, the US Northeast at the
  lowest view 32.8 became 52.2, the whole globe with its night half in view 50.4 became 63.7, and
  Europe at noon 47.0 became 51.8. At 2560 x 1440 the same views went from 24.7 to 39.5, 18.9 to
  33.9, 27.6 to 32.8 and 24.0 to 28.4.
- Of the 33 ms more over Europe at 3436 x 2051, the tiny lights take about 24, working out the
  ground under each pixel and laying the colors about 6, and the glow about 2. By day each row is
  still worked out to find where the night falls, which is the 5 ms at noon.
- **The first build in the tree took 97 ms over that view of Europe.** It came down to 80 by reading
  the glow at every 4th pixel and row from its own query, reading the lights only where the land
  covers a pixel and the night has fallen, letting the coarser cells take over across the middle 0.4
  of each octave rather than all of it, drawing three hashes a cell where it drew five - two 16-bit
  draws and a byte out of one - with no division in a cell, passing over 8 pixels with no light in
  the texels about them, and keeping the land's cover in bytes and only while the lights are drawn.
  What one level alone saves goes by the altitude: over that view most groups of 8 pixels still read
  both.
- To watch: a pixel at night on land reads 4 cells at one level or two, so the cost goes by the lit
  land in view. Reading each cell once for all the pixels it reaches would pay only where the cells
  stand wider than about 2 pixels; with smaller cells, and rows of pixels slanting across them, the
  cells about 8 pixels outnumber their 32 reads.
- Known: at the 180th meridian the cells' columns wrap at a whole count of cells, so the column
  there is narrower, a seam too fine to see. The lights show once the land's map and the lights are
  built, and the flat land drawn before holds none. The lights do not twinkle. The towns' sizes are
  random draws, not populations, so the largest sprawls stand anywhere.

**MillScene's Information page credits Natural Earth** (Oj, 2026-11-12, "Add that to the MillScene
information page, with a link and their wording"), the one outside source of the Earth scene: its
coastlines and its sea's depths. The paragraph is Natural Earth's own suggested credit, added
through AppContext::addInformation. The page links an address written from https:// alone, so the
site reads https://naturalearthdata.com where Natural Earth's wording has naturalearthdata.com.
Above it the page says the Earth scene is a piece of art and does not claim to be accurate (Oj,
"Also add that the Earth scene is a piece of art and doesn't pretend to be any accurate").

**The night lies by the ground under it** (Oj, 2026-11-15, after the Mill's near layer took a shade
weaker for lighter tones: "btw there's the same issue in Earth with the night Antarctica"; asked
whether the clouds should follow, "they should - but they already have their own routine, and the
overall strength may increase - the previous value was chosen so to not dark antarctica so much").
The night's shades were laid over the ground as they were, so Antarctica's ice kept a tenth of its
white, as dark land did, and went gray. rasterizeNightBand reads the band's ground under each pixel,
the sea and the land as laid so far, and nightOverGround weighs the night's opacity by the ground's
luma, from k_nightOverBlack, 1.16, of its own over black to k_nightOverWhite, 0.82, over white,
never past whole. Deep in the night, at 0.9, black ground is hidden whole, the realistic sea at a
luma of about 0.2 keeps 2 percent of its color, the green land at 0.34 keeps 6, and the ice at 0.97
about a quarter, as light as the moonlit clouds over it. Over a pixel the ground covers in part, the
night keeps that much more of its own opacity. The clouds keep cloudShades, and the towns' lights,
which give light, are laid after the night as before.

A sheet of the ice keeping a quarter, a third and a half at deep night, in both looks: Oj picked a
quarter. In the container's harness at 1920 x 1080 the frames cost the same within the noise of two
cores: the whole globe with Antarctica at night about 16 ms, the lowest view at night about 30. A
whole-globe view, 6 notches up, shows Antarctica half in the night at 90 seconds.

Then (Oj, 15:41) "Make the Earth night darker". Shown, in both looks, the moonlight dimmed to 0.75,
0.55 and 0.4 of its Okhsl lightness with the deep night at 0.92, 0.94 and 0.96 of opacity; Oj picked
the darkest. Moonlight is 1A202E, where it was 46536E, and the night's last stop 0.96, where it was
0.9. k_moonlitShareOfNight keeps 0.125 / 0.9, so deep in the night the moonlight is 0.13 of the
view, of a dimmer color; the clouds, drawn toward the moonlight by the night's opacity, go to a
dark blue-gray; ice, under k_nightOverWhite's 0.82 of 0.96, keeps a fifth of its white, where it
kept a quarter. The towns' lights are laid after the night and keep their strength.

## ChaseScene

**The camera stops differently in the two episodes**: over 1.4 seconds after the log, within 0.4
seconds at the branch. With the log's stop in both, the wolf came to rest beyond the tree in the
second episode. Where he lies is measured from the obstacle for the same reason. The camera
stands until 0.82 of the episode and is back at full speed at 0.9.

The mountains and hills are single paths across the frame, their heights sums of waves that each
repeat a whole number of times per period. Drawn tile by tile, the antialiased edges of two tiles
overlapped and showed a seam where they met.

On his back, the wolf's head turned into the ground until `headTurn` took `0.7 * onBack`.

**The second episode's run** (Oj, 2026-11-09: "the wolf accelerates, gets dangerously close to
the hare, then a bit lags behind and with a great effort makes the final jump to the Hare - and in
the middle of the air meets that nasty branch"). branchRunAt states it as eased stretches, in
shares of the episode: closing in from 0.14 to 0.29, a snap at her tail, dropping back by 0.41,
coming on again from 0.43, a crouch, the takeoff at 0.555 and the branch at 0.58, where the camera
starts to stop as before. The leap is a parabola whose top would come at 0.585, so the branch meets
him just short of it, 62 units up. Everything from the camera's stop on keeps its timing.

The branch was raised to the height of his head in the leap - its end 143 to 150 units over his
feet, where it was 68 to 74 - and lengthened, so its end stands clear of the crown. The hare passes
under it without ducking, and the running wolf would have too. At the contact its end sits at his
nose. Placed nearer, it showed behind his head, as if run through it.

Positions are chase units, which a narrow frame scales down, while the sprites keep their size. At
500 x 700 the wolf's closest approach overlapped the hare, so his gap to her and the branch's
reach from him are divided by `closeness`.

The hare bolts 50 units ahead as he closes in and gives 30 back as he drops back (hareBoltAt).
In this episode her run ahead after the stop starts at 0.57 rather than 0.5, so she does not draw
away while he is in the air. WolfPose gained `leap` for the pose in the air: the forepaws reach
down ahead and the hind legs trail, which sprawl's legs stretched flat did not show.

**The jaws in the leap** (Oj, 2026-11-09: "when he leaps he's opening his snout showing the teeth
so big that you wonder how they were fit with the snout closed"). WolfPose gained `jawOpen`: the
snout lifts 0.45 rad and the lower jaw drops 0.9 about the back of the mouth, the mouth between
them is filled dark, and the teeth grow out of the gums with the opening, to a fang on each jaw
longer than the snout is deep. Rendered three ways - fangs, a row of saw teeth, block chompers -
and Oj picked the fangs. A first try opened the lower jaw alone, 0.95 rad, with teeth up to 16
units: they were longer than the gap and crossed into a jumble, so the snout lifts too and the
fangs stand at different places along the two jaws. The jaw opens from 0.558 to 0.569 of the
episode, and the branch shuts it within 0.004 of the contact. With the jaws shut the wolf draws
as before, pixel for pixel.

The snap at his closest opens the same jaws (Oj, "The snap too"): from 0.286 of the episode they
part on her tail, and shut from 0.297 to 0.2995, as the lunge ends.

**The hills stand back** (Oj, 2026-11-09, "Make the layer before mountains duller", then C of
three renders - grayed, hazed a third of the way, hazed past halfway): the hills and their trees
are their greens taken 0.55 of the way to MountainFoot. Their trees have colors of their own, so
the big tree of the second episode keeps its greens.

**The first episode's obstacle** (Oj, 2026-11-09: "Cycle between a few first run obstacles - a
log, an apple, a boot, a hedgehog", then "a hedgehog turns into a ball after the hare passes, after
the wolf trips swiftly walks away"). k_firstRunObstacles is taken in turn by cyclesPassed, and the
turn changes while the obstacle is off screen. Each is drawn in units about where it meets the
trail; the log, moved into that frame, draws pixel for pixel as before. The wolf trips and the
hare jumps the same way over all four. The hedgehog's face was first the trail's tan and vanished
into it, and the hedgehog read small, so the face is a darker brown and the whole a third larger.
Its outline runs over the top from left to right and, as it curls, on round under the body - a
whole turn for the ball - while the face shrinks into the spines about the neck. It curls from
0.002 to 0.012 after the hare passes over it, unrolls from 0.598 to 0.61, and from 0.612 walks off
to the left at 160 units a second (k_hedgehogWalk), its feet pattering every 9 units.

Then (Oj, "a rubber duck which deflates on the wolf's impact, a ball that only rolls off a little
after the collision") two more turns. The duck deflates from just before the trip to 0.02 after
it: it is drawn scaled 1.2 wide and 0.38 high at the end, about where it meets the trail, its head
drooping 0.5 rad, and three streaks of air behind it at 4 d (1 - d) of their color. A first try
took the streaks' strength from a bell, which never reaches 0 and left them showing at rest. The
ball rolls k_ballRoll (40 units) in 0.05 of the episode, easing out, turned through the distance
over its radius; the roll is folded into its place on the trail as the hedgehog's walk is.

Then (Oj, "a patch of grass") a seventh: eleven blades, the back ones darker, each bending from its
root by its own tilt plus bladeLean, more for a taller blade. Unasked, the grass reacts: it is held
flat, 1.1 rad, for 0.012 of the episode while his legs are in it, then springs back - a cosine of
0.02 dying away over 0.0375, about 0.75 s. A first try let it go at once and it flicked back while
he was still on it. It died away over 0.015, about 0.3 s, until Oj asked that it rock "more for a
while" (2026-11-10) and picked 0.75 s from 0.3, 0.75 and 1.5 s mocked up.

**Two obstacle runs, then the tree** (Oj, 2026-11-09, asked for one more obstacle and picked the
rake from four offered, then "swap the log with banana peel, then loop 2 obstacles one tree",
confirmed as three runs a cycle). The cycle is 60 seconds (k_cycle, cycleDuration) and three
episodes; k_branchEpisode is the last. The camera stops are k_tripStop and k_branchStop, chosen by
the episode; travelAt adds the earlier episodes' shares and periodNear the whole cycle's, so every
layer's period moved a little and the landscape is no longer the 40-second one. The runs before the
tree take k_trailObstacles in turn by cyclesPassed x 2 + episode. The log, its colors and drawLog
are gone; its dark brown stays as Bough, for the branch.

The banana peel flies 70 units ahead over 0.045 of the episode, easing out, up a parabola of 60
units and through two turns, and lands flat. The first peel had thin flaps that read as sticks; it
is half again larger with fuller flaps. The rake turns about the back of its head: its handle rises
1.75 rad over 0.006, drops back from 0.012 to 0.024 and bounces 0.15 rad. Drawn under the wolf, the
handle passed behind him, so while it swings it is drawn over him. His face is ahead of the tines
when they are trodden on, so a fixed swing crossed it for a frame; from 0.001 to 0.01 after the trip
the swing is drawn toward the angle that lays the handle across his snout (rakeOnFace), and his head
is knocked back 0.35 rad. At 80 units the handle stopped short of his face; it is 110.

**The boot falls over, the apple trades places with it, and the tree bears apples** (Oj, 2026-11-09:
"The boot falls on its side", then "swap the boot and apple. Make the tree an apple tree and apples
fall when the wolf hits it"). Caught at the toe, the boot turns about the back of its heel, a
quarter turn in 0.012 of the episode with the angle growing as the square of the time, and rocks
back 0.12 rad; in a side view, lying on its back is the nearest to on its side. The tree carries six
apples, the trail's apple at 0.55 of its size (k_treeApples). Four let go 0 to 0.006 after the wolf
hits the branch (sinceHit), fall at k_appleGravity, 1200 units a second a second, with
k_episodeSeconds turning episode shares into seconds, bounce once to a third of their landing speed
and lie on the trail; two stay up.

**The apple splits** (Oj, "The apple reacts at the wolf impact too" - the split was my pick, with a
squash or a kick offered). From 0.001 before the trip to 0.008 after it, each half leans 0.55 rad
out about its outer foot and slides 3 units apart; its cut, seen turning toward the viewer, is an
ellipse that widens from a line to 5.3 units, cream, with two seeds. The stem and leaf stay on the
right half. drawApple takes the split; the tree's apples pass 0 and draw whole, as before.

**The hare takes an apple** (Oj, "The hare grabs an apple that has been dropped from the tree", then
"showing her teeth too"). The run's next episode starts with her empty-pawed, so she eats it before
she runs on. k_hareApple is the fallen apple nearest where she sits; restingPlace gives where it
comes to rest, and from that the scene works out where her feet go for her forepaws to be over it.
HareApple: she hops back from 0.688 to 0.708 (a hop of her own, the sitting let go for it), lifts it
to her chest by 0.716 - the tree stops drawing it from 0.708 - and takes five bites 0.02 apart from
0.73. At each bite the apple rises 11 units to her teeth and comes back smaller, its size the square
root of what is left, and four crumbs, skin and flesh, fly from its top under k_appleGravity. A
first try bobbed it 6 units, which stopped well short of her mouth. HarePose gained holding (the
forepaws turned to 2.4 rad, up at the chest) and teeth (two front teeth under the nose, up to 6.5
units long, over a dark mouth): 0.4 while she holds the apple, full at each bite. Both 0 draw her as
before.

Her place was first worked out from where the apple lay at that moment. Once the camera moved on,
the ground carried her back toward the wolf, and her hop, which follows the ground she covers, stood
still in mid-air (Oj: "she turns around, jumps and freezes in the air while the wolf getting really
close, that looks strange"). The apple's place is taken while the camera stands (treeWhileStanding),
and from 0.86 she runs on from there as before.

**The wolf closes in over the trail** (Oj, "On the first runs, the distance between them keeps
shortening until he hits an obstacle"; of two ways he picked the one where both of them show it). He
came up 60 units by 0.5 and held there, 290 units behind her. He now runs from k_wolfChasing to
k_wolfBehindHareAtTrip (150) behind her feet along the square of the run's share to the trip, so he
gains ever faster, and his nose is half a hare short of her tail as his paw finds the obstacle. That
gap is held in pixels, divided by closeness, as the branch run's closest one is.

The obstacle still sits 30 units ahead of him at the trip, so she clears it later (0.532 rather than
0.511), and he lands 70 units on from where he tripped, nearer where she sits. She starts to run on
ahead at the trip rather than at 0.5, where her pulling away undid his last gains. His strain
follows what he has gained - head down, eyes on her - and lets go over the first fifth of his fall.
Her alarm rises from 0.3 to the trip and goes over the next 0.03 - ears flat, longer hops.

Landing 70 units on from the trip put him 180 units short of where she sits, against 320 before (Oj:
"the distance should restore when he tripped - she keeps moving and stops at the safe distance"). He
now tumbles to k_wolfDownAfterTrip (-70), where he lay before: the camera keeps slowing over his
fall, so he still goes 160 units on over the ground, and she runs on from the trip to sit where she
did. The obstacle lies just behind his tail, and the rake's handle reaches under the tip of his
tail.

**What stands by the path** (Oj, "in the middle of the first run put a casual object on the path
side, which does NOT slow them down. After the first tree encounter that should be an apple"). Of a
toadstool, a signpost and a bucket he named his own - a boulder, a grass tuft ("reeds from the mill
scene can be reused"), a larger flower, a bird that flies away - then "All four to take turns, the
apple fits between the first tree encounter and the obstacle apple, other gaps will take other
objects". A round of four cycles has twelve encounters, so twelve gaps; he filled the seven left
with the toadstool, the signpost, a frog that hops off the path, a snail, a butterfly that flutters
up, a banana peel and a tree stump, the peel as a warning ahead of the one on the trail. The order
in k_roadside is mine: the creatures each open a run to the tree, the reeds come before the duck and
the boulder before the ball.

Each passes the middle of the frame at 0.28 of its run, or 0.12 before the branch (the wolf surges
from 0.14). Its clock, sinceHareClose, starts as the hare comes within k_hareClose (70) and is
worked out from where the hare runs before the trip, so it needs no state. The draw loop also takes
the next run's thing, placed by the camera's travel to the run's end, so in a frame wide enough to
show it early it comes in from the edge rather than appearing at the run's start; at 32:9 the tree
run's thing comes into view at 0.95 of the run before. Reusing the mill's reeds took two fields on
ReedsPose, lean and inWater, whose defaults draw the mill's as before. The gust follows hareX and
wolfX, each passing leaving a wake that bends the reeds and the daisy after them.

Then "the road sign may revolve around": the board turns about the post, its x scaled by the cosine
of the turn with a floor so it stays a sliver edge-on, shaded as it turns away and plain on the
back. Of ending as it was (three turns) or pointing back the way they came (two and a half) he
picked the second. "the boulder may bounce": three hops, small after the hare, high after the wolf,
small again; first timed as each passed, they were hidden behind the runners, so each comes just
after one has cleared it.

Then (Oj) "banana peel hopes like a boulder, toadstool umbrella hopes when the hare passes, when the
wolf passes lands beside the leg, the flower sway when the wolf passes loses petals". hopAt and
hopping are the boulder's bounce, shared with the roadside peel, its heights in units of the verge
(the boulder's 5, 16 and 5 at its 1.35 scale); the peel gained a shadow for it. The cap hops on the
stalk 0.34 s after the hare comes close and leaves it at 1.32 s, flying 0.45 s to lie 19 units on
with its rim on the ground, turned 0.3 rad back. Five petals leave the daisy from 1.12 s, 0.035 s
apart, while the wolf hides the head. They start from where they would be at a nod of 0.48, the
height of his wake, so the step from the real nod is hidden behind him; they fall at 18 units a
second, gathering 28 a second each second, drift 55 a second after him and land in about 1.2 s.

Then "The warning apple jumps, reeds lose their fur": the apple takes hopAt like the peel. ReedsPose
gained fur, which narrows each head to 0.35 of its width at 0, and the scene takes the reeds from 1
to 0.35 over 1.0 to 1.3 s, while the wolf hides them. drawReedFluff tears four tufts from each head
between 1.02 and 1.27 s, each at its own pseudoRandom time, speed (45 to 75 units a second), rise
and size, from where the head would be at a lean of 0.5; they thin out over 1.6 s. Released at one
time and speed, the first tufts flew in rows like strings of beads.

Then "while the wolf rests the beach ball slowly rolls off". It first rolled back down the trail
from 0.64, gathering speed until the camera carried it away; Oj: "not completely rolls off just a
tad and stops naturally", so it rolls back 30 units over 0.64 to 0.74, eased in and out.

**The near verge** (Oj, 2026-11-09: "Put on the closer side of the Chase path casual objects too, in
different order, with mismatched period, so the combinations repeat never, or for a looong time").
The first mockup stood the near one 100 units ahead of the far one in every run, taken from a list
of its own by the golden ratio's fraction a run, with lists of 13 and 11 offered beside it. Oj: "Set
mismatching distance and offset between the neighbors in far and near rows so the rows are
independent and not aligned, use the same objects number". The near row stands at its own spacing
along the trail: a cycle's travel (14,388 units) over 2.618, the golden ratio's square - 5,496
units, about 1.15 runs - the first half a spacing in. Its places drift through every moment of the
runs; in the first two cycles one stands by the boot as the wolf trips and one beside the hare where
she sits under the tree.

A near place can come by while the camera stands, while the hare runs ahead past it or while the
wolf lies down, so the far row's clock - worked out from where the hare runs at full speed - does
not serve it. The second mockup started the hare's part of the stirring when she came close and the
wolf's part when he did, both found by going back over the scene's time. Oj: "there should be a
trigger moment starting a casual object animation after which it runs only forward without pauses
and don't track a subject". The hare's first coming close became the one trigger, and the stirring
played on from it as in a pass at full speed. The gust is the far row's wake worked out for the two
running by at 330 units a second, the wolf k_wolfAfterHare behind her - 0.89 s, the far row's gap in
a run over the trail at closeness 1. The daisy's petals and the reeds' fluff still leave from
k_nodBlown and k_leanTorn; at 1.12 s the scripted wake is 0.03 short of its height, about a unit at
the daisy's head.

The trigger is found by stepping back from now 0.05 s at a time until the place stood 1,800 units
ahead of the middle of the frame, keeping the earliest step at which the hare went from short of it
to close, and bisecting that step 16 times. It is the first coming close and not the last, since
under the tree she hops back past a place to her apple and comes by it again. hareXAt is the hare's
place taken out of draw, so the search reads the motion draw shows. It works the apple hop out in
units where draw worked in pixels, which moves at most four pixels by one level in the branch run
from 0.705 to 0.94; with the near row left out, every other frame is as it was (640 x 360, 1600 x
500 and 400 x 600, four cycles). Frame time at 1920 x 1080 is the same within noise, 5.4 to 5.8 ms a
frame either way.

The near row stands 38 units below the ground line, on the grass at the trail's near edge, at 1.15
times the far row's size. It is drawn after the wolf, the daze stars and the dust, before the front
grass. Its frog hops toward the viewer, growing, where the far one sits on the trail and hops onto
the far verge, smaller each time. The far frog first stood on the verge and hopped on up the
meadow. Oj: "The other side frog hops into the middle of the air. Put him initially close (onto the
trail), so he ends on the side." It now starts a little past the trail's middle, so the same two
hops end on the verge. The place along the trail is a double, cyclesPassed times the cycle's travel
plus the cycle's own, which holds at 100,000 cycles.

Then (Oj) "wolf passing and hare passing animations should have their own trigger moments". The
wolf's first coming close is a second trigger, found in the same pass back over time with wolfXAt,
the wolf's place taken out of draw as hareXAt was; the far row and the runners are unchanged by it
to the bit. RoadsideMotion carries wolfTime, the clock the wolf's part of the stirring runs on: the
far row hands it sinceHareClose, the near row the seconds since he came close plus k_wolfAfterHare,
so the timings in the draw functions stand as they were. The wolf's part is the boulder's, the
peel's and the apple's second and third hops, the signpost's second turn, the toadstool's cap
leaving the stalk, the daisy's petals, the reeds' fur and fluff and the snail coming out again. The
near gust is two scripted wakes, each from its own trigger. Under the tree a daisy the hare passes
as she runs on keeps its petals while the wolf lies dazed and loses them as he comes by, about six
seconds later.

**The leap's ends and the apples go round in turns** (Oj, 2026-11-09: "Suggest ideas to make the
tree collisions vary from run to run", then "let's do your pick and my option is that sometimes he
meets a flying bird instead of a tree"). My picks were a different tree each time, flying into the
trunk, leaping onto the branch, and how many apples fall with one dropping off his head; his was the
crow. LeapEnd goes round in a turn of four cycles, and treeRunOf picks it from cyclesPassed. Cycle 0
is the low branch and four apples, the run as it was. The camera's timing is the same in every
variant: a cycle's travel has to stay whole for periodNear's tiling, so each way down fits the
camera's stop rather than moving it.

Oj then: "Fruits stay always apples" - pear, plum, cherry and apricot trees went. On "A couple of
apples survive always" the tree took eight apples, two of them new, and the two at the top of the
crown never fall; of six falling out of eight, two out of six, or dropping the variant, he took six
out of eight. Cycle 0 differs from before only by the two added apples on the crown, 117 pixels at
640 x 360; the first two runs are the same to the bit.

**Into the trunk** flattens him against it by 0.584, slides him down by 0.618 and topples him back
onto his back by 0.645. At the trunk's foot his middle stands 66 units over his feet's line; at 48
his hind legs went below the ground.

**Over the branch** he leaps 150 units high, tops out at 0.572 and lands with his middle 30 units
past the branch's end, where the low branch ends in the other cycles. WolfPose took `dangle`, legs
and tail hanging straight down, for while he lies across the branch, which gives under him and
springs back as he slips off at 0.70. Oj on the first version: "in 'over the branch' the branch is
facing the other way" - asked which way, he picked the branch mirrored to the trunk's far side, tip
away from him. The first mirrored version kept the tree where it stood and carried his leap 266
units further in the same half second, past the trunk. Oj: "in over the branch the wolf jumps the
same way, only the tree position is offset to the left so he lands on the branch". The trunk now
stands 75 units short of where he lands, 45 before the branch's end, and trunkFromBranchEnd(LeapEnd)
answers the trunk's place for everything that works from it - the apples, the hare's hop to hers,
his head under the falling apple.

Under that tree the hare sits about 300 units past the trunk and hops back to her apple, which lies
78 units past it. He slips back 85 units down the branch and lies at the trunk's foot, so his tail
stops short of her; at 40 he lay where she eats, and his tail reached into her. Taking an apple on
the trunk's near side instead put the trunk between them, but she eats facing left, away from him.

**The apple off his head** was the third AppleFall, in a turn of three cycles: the nearest apple at
least 40 units over his head at 0.66 dropped onto it and bounced 40 units on, and the hare hopped to
it. Taking the hare's apple there regardless had left his head above it in one leap's end, where the
drop came out as the square root of a negative and the apple never fell. Oj (19:58): "remove the
variant when the hare gets close to the wolf to get the apple" - after the low branch and the trunk
the apple lay by his head and she hopped onto him to take it. With Four and Six left, a turn of two
by cycle would tie each to a leap's end, the low branch and over the branch always four and the
trunk always six. The fall changes instead from one turn of the leap's ends to the next, as the
crow's start does, so eight cycles show every pairing.

**The crow** stands in for the tree, flying at him 160 units a second at the height of his head. Oj:
"The crow have two initial positions - one as you has shown, and the other one is sitting on a stump
and getting scared by their arriving". The crow comes in every fourth cycle, so a turn of two by
cycle would land on the same start every time; CrowStart goes by how many crows have passed instead.
The stump is the roadside one at 1.8 times, 44 units past the branch's end on the far verge, drawn
before the runners while the crow is drawn after the wolf. The crow sits pecking, looks up about two
seconds before and springs up 0.4 s before his face meets it. Then the hare is about one of her
lengths from the stump at 1920 x 1080, 1600 x 500 and 400 x 600; at 0.55 s she was still well short,
and it went up unprovoked.

**The other couple** (Oj, 20:11: "another idea - they are meeting another couple going the other
direction and the two wolfs collide"). Asked where and how the hares pass, he took a fifth way for
the leap to end and one hare bounding over the other. The other couple is ours turned about the
point on the ground where the wolves meet, which holds still on the ground while the camera moves -
the mirror of our wolf's middle is `2 * meeting - his` on screen, his pose drawn in a frame turned
about that x. So the other pair runs at our speed and does all ours does, and nothing of theirs is
worked out on its own. The wolves leap as at the low branch and meet where its end would be, and
both fall as from it. The hares cross where the mirror crosses itself: haresCrossAt halves the span
from 0.4 to the contact 20 times for when our hare reaches the meeting point, about 0.572 at 1920 x
1080. Then both wolves are in the air, so the hares pass under them. The bounding hare rises 70
units at the top over 0.012 shares either side, the other crouches with her ears laid back; ours
bounds in one turn and theirs in the next.

LeapEnd's turn is five cycles long, and the apple fall, the crow's start and which hare bounds
change from one turn to the next, so the whole repeats in ten cycles; cycles 1 to 4 are the same to
the bit as before. The two couples close at twice the running speed, so at 1920 x 1080 the other
hare is in view 0.8 s before the wolves meet and her wolf 0.6 s; offered to slow them, Oj kept it.
What stands by the path stirs only for our two.

Then (Oj) "Give them different coats": of a black wolf with a gray hare, a brown wolf with a white
hare and a rust wolf with a dark brown hare, he took the black and the gray. WolfSprite and
HareSprite take their fur as a WolfCoat and a HareCoat, as ReedsSprite takes ReedColors, and
ChaseCoats holds the gray wolf and brown hare that were the sprites' own colors beside the two new
coats.

Then (Oj, 20:29) "slightly shift other couple timings after the collide". Their poses are worked out
again at a time of their own instead of being ours turned: draw holds the wolf's and the hare's
moment as wolfAt(t, travelThen) and hareAt(t, travelThen, over, ...), ours called at the episode's
time with the same arithmetic as before, so our two are the same to the bit. Their hare's time runs
k_theirHareAhead (0.008, 0.16 s) ahead of ours, eased in from 0.59 to 0.61 while she runs on; their
wolf's runs k_theirWolfBehind (0.012, 0.24 s) behind, eased in from 0.64 to 0.70 while he lies
still, so no shift shows as it comes in. Their hare turns to taunt and runs off sooner, their wolf
gets up later, and his leg twitches and daze stars go out of step with ours. Up to 0.59 every frame
is as it was.

hareXAt, wolfXAt and cameraShare left ChaseScene for the file's anonymous namespace, since they take
the run's LeapEnd and TreeRun, which live there. With all of it, frame time at 1920 x 1080 is the
same within noise.

**Twice as much by the path** (Oj, 20:36: "place the side objects denser. Add a cow on the stump
that success to fly away", then "sorry its a crow, my typo"). Asked how dense, he took twice on both
edges. The near row's spacing is halved, twice the golden ratio's square of places in a cycle. The
far edge keeps its place in each run, since the warning banana peel and apple rest on it, and gains
a row between: three in a cycle's travel at even spacing, the first 0.81 of a spacing in. The runs'
places sit 1,848, 6,633 and 10,362 units into a cycle of 14,388, and that share sets each
between-place about halfway between two of them, the nearest 1,681 units off. The between row is the
near row's machinery on the far edge - drawNearVerge became drawVergeRow with a `nearEdge` switch -
so its stirring starts by the same search for when each of the two came close.

The crow on a stump is the thirteenth object, in the near row and the between row only, so the runs'
row stays in step with the trail obstacles. It is the leap run's crow at half the size on the
roadside stump, pecking at it, springing up as the hare comes close and flying off ahead at 300
units a second, climbing like the sparrow. Frame time at 1920 x 1080 is the same within noise.

Oj (20:49): "twice as often was a bad idea, now there's a clutter around the tree action". The far
between-row's third place, 13,477 units into the cycle, stood 13 units from where the camera stands
for the tree, 13,464, so every cycle had something by the tree, and the near row often added one.
Going back to the old density was shown first; Oj: "consider other options to clear them off of the
trees". Of leaving the tree's stretch empty, pushing what falls in it out to its edges, doubling
only over the trail, and the old density with the stretch kept clear, he took the first. Neither row
has a place within k_treeStretchReach, 700 units, of the tree's standing point - wider than the half
of a 16:9 frame, 533 units - and the check comes before the search for the two's close moments, so a
left-out place costs nothing. Even spacing could not keep the far row's third place clear of both
the stretch and the runs' places by more than 660 units, so it is left out rather than moved, and
the far edge has five a cycle.

Then (Oj, 20:59) "offset the closer row more"; shown the near row moved toward the viewer, he
answered "more to the right, further from the opposite-side siblings". The rows are spaced so they
never fall into step, so moving the whole near row along would only change which pairs stand
together: in the first ten cycles 14 of 60 near places stood within 350 units of a far one, the
closest 55. Instead a near place within k_nearClearOfFar, 500 units, of a far place - the runs'
three and the between row's two, worked out per call from cameraShare - moves on to 500 units past
it, and the tree's stretch is checked after the move. With the far places at least 1,680 units
apart, a moved place lands clear of the next far one and of the next near one, 2,748 units on. The
check is cheap; frame time at 1920 x 1080 is the same within noise.

**The snap in the first run** (Oj, 21:16: "Make the wolf clang his teeth on the first run too one
time"). Over the trail he is 185 units behind the hare at 0.5 and 150 at the trip, too far for his
jaws to reach her tail, where the tree run's snap comes at 122. So in episode 0 he lunges
k_firstRunLunge, 60 units, at k_firstRunSnap, 0.5 - a bump 0.012 wide, carried in wolfXAt so the
stirring by the path sees it - and his jaws open and shut as at the tree run's snap, through
chompAt, which branchRunAt now calls too with the same arithmetic. The hare's next hop rises 0.8
higher, a bump 0.008 wide just after the snap. The second run and the tree run are the same to the
bit.

Then (Oj, 21:21) "the snail stick out its head a little earlier". It came out from 1.8 to 2.6 s of
the wolf's part of the stirring, and at 1920 x 1080 the camera carries the near snail out of the
left edge at about 2.3 s, so its head was barely seen. It comes out from 1.3 s, as the wolf's tail
clears it, to 1.9 s.

**The trips kept clear** (Oj, 22:03: "Clear the side objects off the collision stretch", then 22:13:
"by the 'collision stretch' i mean the wolf's tripping site"). The between row's places, 3,885 and
8,681 units into a cycle, stood 24 and 35 units from where the camera stands at the two trips, 3,861
and 8,646, so in every cycle the wolf came down beside one of them in both trail runs. Its third
place stood by the tree and was already left out. The clear stretch now reaches round the camera's
stand in each of the three runs: k_treeStretchReach became k_collisionStretchReach, still 700 units,
and drawVergeRow takes each run's stand from cameraShare at k_cameraWaiting.

Left at 0.81, the between row would have lost all three places, so it moved. Two places were shown:
A, about where each run starts, and B, just before the trip's stretch - an offset of 0.63, 830 to
870 units short of a stand, going by about 1.5 s before the trip, while its stirring could still be
playing as he falls. Oj took A. k_farBetweenOffset is 0, so the places stand 0, 4,796 and 9,592
units into a cycle, 924 to 946 units past a stand. The nearest of the runs' places is the tree run's
own, at 10,362, 770 units off. The far edge has six a cycle again. The near row loses 1.24 places a
cycle to the stretches, against 0.51 before, and keeps 4.0.

The in-between place and the tree run's own stand 770 units apart, under twice k_nearClearOfFar, so
a near place moved past the one could land within 500 units of the next. The far places are sorted
along the trail, and clearOfFar goes over them in that order, moving the place on past each far
place it is still within reach of. Over the first 1,000 cycles no near place stands within 500 units
of a far one or within 700 of a stand. Frame time at 1920 x 1080 is the same within noise.

Then (Oj, 22:22) "the side objects shadows are black". The shadow helper in drawRoadside and the
toadstool cap's shadow called withOpacity on ChaseColors::Shadow, which sets a color's alpha rather
than scaling it, so the shadow's own 0x47 became 0xFF and the shadows of the apple, the banana peel,
the signpost, the toadstool, the tree stump, the bird, the snail and the crow's stump were the
shadow color at full strength. They take faded, which scales the color's own alpha, and match the
shadows the hare and the wolf cast. ChaseColors::Puff, 0xB3, goes through withOpacity the same way
for the duck's air streaks.

**The mill's themes** (Oj, 2026-11-10 01:18: "I can easily see how Chase and Mill can share themes",
01:26: "1. shared" - one pick for both). Whether the figures should take the theme's light was left
to mockups: Chase in five themes, its world from the theme, the figures once in daylight colors and
once darkened as far as the meadow is darker than in daylight. Oj: "They both seem OK to me".
Daylight was recommended and taken: in the theme's light Cyberpunk Night turned the hare red and the
wolf purple, and Calm Night made both dark silhouettes.

ChaseColors' world colors became ChaseWorldColors, rebuilt every frame from the worn theme by
worldColorsOf, with k_daylightWorld the old values. The trail by a per-channel ratio came out purple
at night and pink on snow, so it is scaled by brightness instead: the square root of the meadow's
brightness over daylight's grassTop, held between 0.25 and 1.15, then 0.35 toward the meadow. The
mockup measured against Fresh Spring's hillTop. Several themes' shadow color is opaque black, so
the Chase keeps its own 0x47.

Bark, leaves and stems are the world's on the tree a run ends at, on the meadow and on the daisy,
and daylight on the tree stump, its sprout, the signpost and the apple, which are objects. The stars
twinkle and the weather comes round twice a cycle: a whole number keeps the loop seamless, and 30
seconds is nearer the mill's 40 than the Chase's 60. The readout's CrowBody and SunGlow, picked that
night, gave way to the theme's river, as the mill's.

**Fireflies** (Oj, 14:20: "Fireflies don't suit, unless they are in background and moving with
camera"). They flew over the whole frame, in front of the runners. A mockup showed two places: A,
over the far hills at 0.6 size, moving with the hills at 0.35 of the trail's speed, and B, over the
meadow behind the trail at full size, moving with the trail. Oj, 14:24: "A is better - less
distracting". Fireflies gained an area and a size for it; drawWeather leaves the fireflies to the
scene, which places them with firefliesOf. The Chase draws them in tiles of the hills' period: a
swarm moved across a frame-wide area by a drift would not have come round at the end of the cycle,
as the frame's width does not divide the hills' travel.

Then (Oj, 14:35) "fade the fireflies": their light and glow stand back toward the mountains' foot as
the hills do, keeping their own alpha.

**Theme tables** (Oj, 2026-11-10 14:48: "themes should be merged into a simple color tables, with
all lacking colors added, and primary and secondary objects color carefully chosen to match the
theme and have enough contrast"). Picked: figures and props, each with its own colors per theme;
named fields. Contrast was picked as 3:1 and 2:1 luminance ratios, then (15:03) "use color
difference": the daylight Chase separates by hue - the brown hare stood 1.07:1 against the far
hills, the gray wolf 1.48:1 - and the ratios turned the daylight wolf charcoal and the daisies gray.
The thresholds, 0.15 and 0.10 in OKLab, sit just above the daylight wolf's 0.117 and hare's 0.123.

The tables were written by a generator (Claude Output\MillScene Scenes\Chase Themes\generator): the
world as worldColorsOf derived it, with the trail and pebbles washed out as far as the theme lacks
color (Vintage Noir's trail was brown); each object lit by the theme (linear light times the root
of the theme sky's luminance against daylight's, at least 0.3), its chroma scaled by the theme's own
colorfulness and by the light, tinted 0.3 of the sky's shift from daylight, capped at 0.08; then
one lightness shift for the whole object, the smallest that reaches its threshold against its
backgrounds, each key color kept between 0.55 of its daylight lightness and 0.3 above it. Without
the lower bound the gray wolf went black in Winter Night and Twilight. Backgrounds: the meadow and
the far hills for the runners, the mountains for the wolves too (Oj, 15:18: "in Cyberpunk Night the
wolf's ears are lost against the mountains"); the trail for what lies on it; the meadow, grass and
far hills for the verge; hills, mountains and sky for what flies. The trail behind the runners
forced near-white figures at night and was left out.

Short where the theme leaves no room: Winter Night's black wolf at 0.07, between dark mountains and
lighter hills; Underwater Realm's gray wolf at 0.149; Desert Dusk's hares at 0.11.

The mill's cow, mill and peeking wolf were measured on renders: each drawn once in magenta for its
outline, every pixel just outside it paired with the nearest one inside, and the 15th percentile of
their color difference taken. 37 of them moved, among them a gray cow in Winter Frost, Golden Hour
and Paper Sketch where the white one stood on light ground, a lighter mill in the night themes, and
Lunar Eclipse's peeking wolf, which was the tree's own color. Vintage Noir's mill stays at 0.055,
gray on gray.

Then (Oj, 15:57) "Yellow objects, like banana and rubber duck should keep read as yellow, the apple
core and beach ball be lighter at night". At night the peel and the duck had gone olive and brown,
the ball and the apple's flesh dull gray. The peel, the duck, the ball's yellow and the flowers'
hearts take at least 0.8 of the light, keep their chroma whatever the light and take half the sky's
tint; the ball takes at least 0.65 and the apple's flesh 0.7. Vintage Noir has no color to keep, so
its yellows are light grays.

Then (Oj, 16:04) "move other effects onto the hills layer". The rain, snow, leaves or petals and
dust fell over the whole frame, in front of the runners. They are drawn now with the fireflies, in
each tile of the far hills, at 0.6 size, falling from the top of the frame to the ground line, which
the meadow then covers. Faded toward the mountains like the fireflies, the snow and rain vanished
against the sky, so they keep the theme's effect colors. drawWeather takes a Weather - the five
strengths and two colors - which weatherOf reads from a theme; the mill draws weatherOf(theme()) as
before, the same to the byte.

Then (Oj, 16:13) "fade too". Weather gained an opacity over its five strengths, 1 unless set; the
Chase sets 0.45, the share of their color the hills keep, so the weather fades against the sky and
the hills alike. Its color difference from what is behind it now runs from 0.05 (Arctic Dawn's
snow) to 0.28 (Vintage Noir's dust); 0.6 was tried as well. The mill is the same to the byte.
Then (Oj, 16:23) "go" on 0.6, which puts the difference at 0.067 (Arctic Dawn's snow) to 0.37
(Vintage Noir's dust).

Then (Oj, 16:28) "the big flower petals and the apples should stay brighter at night". At night the
daisy's petals had gone mid gray and the apples maroon. The petals take at least 0.8 of the light,
as their hearts do, and the whole apple - skin, seeds and leaf - 0.7, as its flesh does. The petal
color is shared with the meadow's little flowers and the butterfly's wing spots, and the leaf with
the stump's sprout, so those rise too. In the night themes the petals go from 0.67 to 0.93
lightness and the apple's skin from 0.41 to 0.56; themes in full daylight are unchanged. Vintage
Noir's apple lifts to 0.63 to stand off its gray trail.

Then (Oj, 16:39) "On toxic waste make petals green, and on Cyberpunk and neon make them some toxic
colors". From mockups of three or four options each (Oj, 16:58: "C C A"): Toxic Waste's petals are
a glowing mint, 9CFFC4; Cyberpunk Night's an acid yellow, E6FF1A, with the hearts darkened to an
amber, D4972D, that the petals would otherwise swallow; Neon City Night's an electric cyan, 00FFF0.
The generator sets them outright after the lighting. The meadow's little flowers and the
butterfly's wing spots wear them too. Each stands at least 0.34 from its meadow.

Then (Oj, 17:07) "On Cyberpunk Night make them magenta, and on Underwater Realm cyan". Cyberpunk
Night's petals are FF00FF, its sun's magenta, and its hearts the lit yellow again; Underwater
Realm's are 00FFFF, the color of its bubbles, 0.22 from its teal meadow.

Then (Oj, 17:10) "Are the two flowers on the lawn supposed to grow together?" They were not: of the
three flowers in each meadow tile, the first two fell 6 units apart, under a flower's 9.5 across,
and every tile repeated the pair. Each flower now keeps to the middle three fifths of its own third
of the tile, so any two stand at least 53 units apart, across tiles too. The pebbles and tufts
never met (61 and 23 units at the closest).

Then (Oj, 17:17) "the same treatment on the same themes to the red objects - toadstools and apples -
red but more toxic". From mockups of a neon red, a hot crimson and a lava red (Oj, 17:21: "C B A
B"): Toxic Waste's caps and apples are lava red, FF3D14 shaded B4290C; Cyberpunk Night's and
Underwater Realm's hot crimson, FF1460 shaded B30B41; Neon City Night's neon red, FF1F3D shaded
B31228. Each shade is its red 0.15 darker with 0.85 of the chroma, as daylight's apple is. The
spots, stalks, flesh, seeds and leaf keep their lit colors. The apples stand at least 0.31 from
the trail, the toadstools 0.36 from the verge.

Then (Oj, 17:28) "In the magic forest, twilight, lunar eclipse and cherry blossom rose to purple
petals", and from mockups (Oj, 17:38) "Lunar Eclipce C, others lighter tones", then (17:47)
"Twilight D, then make the other themes vary them too in the next step - and they are can be merged
with effect petals; Magic forest D, lighter; Cherry Blossom - take the effect petals". A theme now
has three petal colors, petal1 to petal3, beside effectColor2 rather than in ChaseTheme, shared
by the Chase's flowers and the falling petals; ChaseTheme lost its petal. The flowers wear them by
turns - the meadow's three in a tile one each, the daisies and the butterfly's spots by their
place along the verge or their run (petalOf). The falling petals blend from the effect colors to
petal1 and petal2 as far as the theme has petals, so Cherry Blossom's are its old effect colors
and the mill draws the same to the byte. The meadow's petals now all go down before the hearts:
with three shapes a flower's petals waited for the next tile and covered its heart's edge.

Twilight: FCABC4, E69EE8, BC9AFA. Magic Forest: FDC4D5, EDB6EE, C8B0F9 (0.05 lighter, 0.75 of
the chroma). Cherry Blossom: its effect colors FFC8DC and FF96B4 and FFAFC8 between them. Lunar
Eclipse: A15CFF in all three. Every other theme wears one color three times until the next step.

Then the next step, from a proposal for the other 21 themes (Oj, 18:06: "lunar eclipse - duller;
cyberpank - different vivid colors; winter frost - lighter; others are OK"; 18:09: "Midnight -
darker petals, lighter stems"). A theme left with one petal color now wears it and two neighbors:
a colored petal (chroma at least 0.06) its hue turned 25 degrees either way; a white one a blushed
pink and a lilac, 0.05 of chroma as far as the theme has color, no lighter than 0.91, and where
either is lost on the meadow (under 0.10) the first of cream and pale blue that stands off it -
Winter Night takes cream for the lilac, Arctic Dawn pale blue for the pink; Vintage Noir two grays,
0.10 and 0.05 darker. Lunar Eclipse's are the proposal's at 0.6 of the chroma, 0.03 lighter: A07EDC,
7E8DD8, BC73C3. Cyberpunk Night: FF00FF, 39FF14, E6FF1A. Winter Frost: FED1AD, E9DBA6, B0ECBC -
lighter only with warmth, as a light gray, pink or lilac sinks into its snow (0.03 to 0.07 from it).
Midnight: its proposal 0.18 darker with 1.3 of the chroma, B4ABAF, C993A1, AB96C6; its stem and
daisy leaf 0.18 lighter, 2C422B and 2E462F, 0.15 from its meadow, where they stood at 0.04 and 0.02.

Then (Oj, 18:16) "share the stems with the bushes and foreground grass, in midnight even darker
petals", and (18:17) "by bushes i mean the ones on the lawn" - the tufts. ChaseTheme's tuft,
flowerStem and frontGrass are now one field, grass. The stems and tufts already wore the same color
in every theme but Midnight, whose lighter stems had left its tufts and front grass near black; the
front grass was 0.05 darker, and now takes the stems' green, its dark third blade lifted by as much
to keep its step. Midnight's grass is the stems' 2C422B, and its petals 0.15 darker again with 1.15
of the chroma: 877D81, 9D6374, 7F679C.

Then (Oj, 18:26) "On the vintage noire make the apples red". Its apple skin is daylight's, E24F41
shaded 9E2924, the one color in the theme - on the tree, on the verges and on the trail, and the
crumbs the hare bites off. The flesh, seeds and leaf stay gray. 0.21 and 0.17 from its gray trail.

Then (Oj, 18:30) "Make the small flowers blend into the lawn". The lawn's little flowers, petals and
hearts, are mixed half way to the lawn's color at the middle of the band they grow in (63 units
below the ground line, on the hillTop to hillBottom gradient the lawn is filled with), and stay
opaque, so a heart over its petals shows no ring; the batching by color stays. 0.7 was tried as
well: at night it all but hid them.

Then (Oj, 18:43) "Let's experiment - a theme states clear colors - hills, trees, mountains. The haze
color is SkyBottom - SkyBottom is a 100 haze. The scene applies the haze to a layer based on the
distance to that layer - less to the hills, more to the mountains." Rendered in scratch first: an
exponential haze by distance (1 - e^(-kd), d = 1/parallax - 1) at two strengths; Oj took the
stronger for the hills (0.43) and less for the mountains; d / (d + 2.46) gives 0.43 and 0.75 on one
curve, and Oj took 0.75. Taking 0.75 of haze back out of today's mountains asks for black or clipped
blues - their feet are darker than that much haze allows - so each theme's clear mountain color is
a rock (8C8CA0 over 5C5F78) in the theme's light, in the hue of its old mountains at 1.5 times their
chroma up to 0.12; Oj picked that ("B") over the haze taken out in OKLab ("A").

ChaseTheme lost farHillTop, farHillFoot, farTreeTrunk, farTreeCrown, farTreeCrownLight,
farTreeCrownMiddle, farFireflyLight and farFireflyGlow; mountainTop and mountainFoot are the clear
colors. ChaseScene hazed(theme, clear, parallax) draws the mountains (0.12), the far hills from the
meadow's hillTop and hillBottom, their trees from treeTrunk, treeLeavesBase, crownLight and
crownMiddle, and the fireflies from the effect colors (0.35). The generator measures the runners
and props against the hills and mountains as they are now drawn: the hazed hills are lighter than
the old ones, which stood toward the dark mountain foot, so where a runner had been lifted to stand
off dark hills it now goes the smaller way, darker - Twilight's, Underwater Realm's, Steampunk's and
Cherry Blossom's gray wolf and hare, as they are by day; keeping them light instead would have paled
Fresh Spring's brown hare. Winter Night's runners fall short of 0.15 (0.12, 0.13, 0.15) against its
pale hazed snow; Steampunk's gray wolf stands at 0.10.

Then (Oj, 19:27) "blend the foreground grass into the bottom lawn". Three ways rendered: every blade
at half the lawn's color (A), the roots in the lawn (B), and the roots in the lawn with the tips at
half (C). Oj took B (19:33). Each blade is filled with one vertical gradient, from its own color at
the height of the tallest tip (58 units above the frame's bottom) to the lawn's hillBottom at the
bottom, so a shorter blade starts part way down it. drawFrontGrass takes the SceneTheme for
hillBottom. A 3840 x 2160 frame on the CPU path costs the same as with solid blades (1.72 against
1.73 seconds for 18 frames).

In the same message (Oj, 19:33): "on toxic waste the stem color needs tuning". Its grass, 0B240D,
stood 0.02 to 0.05 from its lawn, so the stems, the tufts and the foreground grass all but vanished.
Three greens rendered near the hue of its lime fireflies, each with its daisy leaf 0.08 lighter as
daylight's is: a dim toxic green 26541C, a toxic green 367C14 and an acid lime 5AA925. Oj took the
dim one ("A", 19:39): 26541C, 0.12 to 0.20 from the lawn, with leaves 386D35. The dark third blade
is 214F17, the same green at the theme's own step, 0.017 darker. The generator's lift would have
kept the old blade's low chroma and turned it gray at that lightness, so it leaves a dark blade
alone where the theme sets it.

Then (Oj, 19:46) "On unrealistic themes, the objects like stump, signpost, crow, butterfly should
gain the theme's vibe". Seven themes were taken as unrealistic: Cyberpunk Night, Neon City Night,
Toxic Waste, Underwater Realm, Magic Forest, Midnight Fantasy and Steampunk Adventure. Lunar
Eclipse, Vintage Noir and Paper Sketch were offered and left as they are (20:08); the four themes
out of allThemes were not asked about. The generator's vibes.py gives each of the seven a palette
of slots - wood, woodTop, board, life, stone, crack, crow, beak, wing, bird, shell, reed, spines,
boot, metal and the rest - and maps each plain prop's field to one, with the field whose daylight
color stands for the slot. A field takes its slot's hue and chroma, its own daylight step of
lightness from that key, and chroma in proportion to its daylight chroma against the key's (0.6 to
1.3). The contrast solve then runs on these colors instead of the lit daylight ones, bounded 0.25
below and 0.3 above them. The yellows, the ball, the toadstools, the apples' skins and the petals
keep their own rules.

Two palettes were tuned after the first render. Underwater Realm's driftwood (3F7480) and bird
needed lifting, which paled the coral sign, so both went darker (1F4048, 1A5A90). Steampunk's
walnut was pushed near black against its rust meadow, so its wood is an aged oak (A07A50) and its
reeds copper. Oj took all seven (20:08), with two changes. Cyberpunk Night's rake tines were lost
in cyan, so they are magenta. Neon City Night's sign is "dark fill and bright outline and letters":
its board is 101018 and its outline and writing (bough) 00FFF0, through two slots a palette may
add, ink and handle, which otherwise fall back to the wood. Its rake's handle is a light B0ACD8,
0.34 from the trail where it stood near 0.10. A board a step lighter (16141F) fell short against
the asphalt meadow and lifted the whole group by 0.22.

Then (Oj, 20:25) "On neon city make stems brighter than surface". Its grass, 1B2421 at L 0.25, was
darker than its asphalt lawn, which runs from 333333 to 1C1C1C (L 0.32 to 0.23). It is now 357339,
the hue of its trees (32CD32) at L 0.50 and 0.11 chroma, 0.21 to 0.29 from the lawn. Its daisy leaf
is 478D53, 0.08 lighter as daylight's is, and its dark third blade 306E34, the theme's own step of
0.017 darker. L 0.46 and 0.55 were the steps either side.

Then (Oj, 20:36) "replace the Cherry Blossom acid green with light gray, make the path light rose
grayish pink, calm the vivid blue sky". The sky and the meadow are the theme's shared fields, so the
Mill's sky and hills change with the Chase's. skyTop 1E90FF and skyBottom 6495ED became a calm
88AED9 and C8DEF1 (chroma 0.19 down to 0.075); hillTop 7CFC00 and hillBottom 556B2F a light gray
D8D9DE and B3B4BB. The trail is E6D3B5BB, a light rose gray, and the pebbles A99196. Gray plants
(A) and sage plants (B) were rendered; Oj took B (20:43): the stems, tufts and foreground grass
718F76, the dark third blade 638068, the grass patch 5D7A62, 718F76 and 89A88E, the daisy leaf
88A88E, the reed stems 718F76, and the Mill's lily pad 89A88E. The calmer, lighter sky raises the
theme's light from 0.65 to 0.90, so the runners and props stand nearer their daylight colors.
Two fall short against the gray: the palest petal, FFC8DC, stands 0.07 from the meadow, and the
Mill's white cow 0.11 from the hills, against 0.10 and 0.15; the cow had stood at 0.29.

Then (Oj, 20:47) "Make the lawn-hills darker, add just a bit of green". hillTop is A3AFA0 and
hillBottom 7E8A7C: L 0.74 and 0.62 where they stood at 0.885 and 0.77, with 0.025 of chroma at a
green hue (140). The plants went down by the same 0.145 so they keep their step from the meadow:
the grass 48644D, the dark third blade 3B5640, the grass patch 35513A, 48644D and 5E7C63, the daisy
leaf 5D7C63, the reed stems 48644D; the Mill's lily pad stays 89A88E. The trail stays E6D3B5BB,
0.08 from the meadow's top. The palest petal now stands 0.17 from it and the Mill's cow 0.26, so
neither falls short.

Then (Oj, 21:02) "remove color from vintage noire stems". The world's greens come from the world
dump and were never washed out by the theme's saturation as the trail is, so Vintage Noir's plants
kept a faint green (chroma about 0.02 to 0.03). They are now the gray of the same lightness: the
grass 353535, the dark third blade 2E2E2E, the daisy leaf 404040 and the grass patch 2D2D2D,
373737 and 444444. Its mountains (0.026) and crown (0.012) keep their faint tint, as nothing asked
about them; the props were already gray.

Then (Oj, 21:07) "make trees foliage darker on vintage noire". Its foliage stood near its meadow
(5A5A5A, L 0.47, against hillTop 505050, L 0.43). treeLeavesBase, the shared field the Mill's trees
and the Chase's crowns are drawn from, is 323232, and the Chase's crownLight and crownMiddle 404040
and 373737: each 0.15 darker, and the crowns lose their faint tint. The far hills' trees are these
hazed, so they darken too. The Mill's peeking wolf, 1E1E1E, now stands 0.08 from the foliage it
hides behind, where it stood 0.23 from the old; mill_fix was not run again.

Then (Oj, 21:16) "That can be mitigated by making the hills lighter and the wolf darker - with a
darker wolf it will be pure vintage black and white vibe". hillTop is 9A9A9A and hillBottom
6A6A6A, where they stood at 505050 and 282828; the Mill's wolf is 0A0A0A with ears of 000000, where
it was 1E1E1E and 141414. The wolf now stands 0.17 from the foliage, the trees 0.37 from the hills'
top and the cow 0.27. The hills' top is lighter than the sky's foot (787878), so the ridge reads
against it; 8A8A8A would have stood 0.06 from it. The mill's roof, lifted for the dark hills,
stands 0.09 from the light ones. The same two fields are the Chase's meadow, so its lawn is light
too, and the generator's smallest shift turns its gray wolf dark (3E3E3E) and its hares light
(E1E1E1, E7E7E7) to stand off it; the other couple's black wolf stays darker than ours.

Then (Oj, 21:37) "flowers are invisible on snow - make tham all white. Also white-icy butterfly".
The snow themes are the three with snow falling: Winter Frost, Winter Night and Arctic Dawn. Their
petals are all FFFFFF - Winter Frost's peach, cream and mint stood 0.03 to 0.07 from its snow and
read no better than white - and ONE_PETAL keeps the generator from varying a lone white into a
blush and a lilac. The butterfly's wing is EAF6FF and its edge, body and wing tips 5E8FBF: the edge
is what carries it, as the wing stands 0.03 to 0.05 from Winter Frost's and Arctic Dawn's light
sky. Winter Frost's flowers measure 0.03 from its meadow; the daisy shows against the sky and by
its heart and stem.

Then (Oj, 21:41) "also gray icy path". The three snow themes' trails are a cool gray (chroma 0.02,
hue 245) in WORLD_EDITS, set before the props are measured against them, about 0.10 from the snow
where the trail is drawn: Winter Frost E6C6D2DD, Arctic Dawn E6A1ACB7 and Winter Night E695A0AA,
with pebbles 0.15 darker (97A2AD, 747F89, 68737D). The beige trails they replace stood 0.03 to
0.09 from the snow. The rubber duck and the banana peel moved a little to keep their contrast with
the gray.

Then (Oj, 21:45) "swap the primary hare with the secondary one", and (21:48) "I mean on the winter
theme". Swapping them in every theme was built first - ChaseScene drawing grayHare for our couple,
the icon in daylight's gray coat, the coats reordered couple by couple - and dropped at the second
message. In Winter Frost alone the generator trades the two solved hare coats (SWAP_HARES): our
hare runs gray (A8A39E) and theirs brown (BE936E), each with the contrast it was solved to, as both
are measured against the same backgrounds. The fields keep their names, so in that theme brownHare
holds the gray coat; the alternative, naming the coats by couple, would have changed ChaseTheme
for one theme's sake.

Then (Oj, 21:58) "Make the wind blow the opposite way, and check the dust visibility". The rain
leans down to the left and the blown dust ran to the right; the dust now runs to the left, so the
two agree, its streaks mirrored to trail behind it. Its streaks were stroked 1 pixel wide whatever
the frame's size, so on a 3840-pixel screen they were hairlines; they are a unit wide now, as the
rain's drops are 1.5. Against its sky's middle Sahara Heat's white dust stands 0.24 away, Vintage
Noir's 0.57, Steampunk's rusty orange CC9966 only 0.09 - 0.06 in the Chase, where the weather is
drawn at 0.6. Steampunk's effectColor1 is now FFF2DC, a warm steam white, 0.24 from the middle of
its sky, 0.10 from its pale foot and 0.52 from its rust hills; it is used only for the dust.

Then (Oj, 22:06) "Fade the dust effect on Mill". MillScene draws the theme's dust at half its
strength; the rest of its weather stays whole, and the Chase's weather keeps its 0.6.

Then (Oj, 22:12) "To make Chase more replayable, either start from a new position each time, or
from the previous one". Everything that varies in the Chase - the leap's end, what the tree drops,
the crow's start, what lies on the trail and stands by it - goes by cyclesPassed, and the showcase's
clock starts at cycle 0 each run, so every run opened on the same cycle. The scene now keeps the
cycle after the last one it drew in its view section (NextCycle), as the Earth keeps its orbits,
and adds it to the host's cycles. A random start was the other way; it needs nothing kept, but it
can open on a cycle just seen, where carrying on walks through the whole sequence before any cycle
comes back. A run starts at the beginning of its cycle, not partway into the one it was left in.

Then (Oj, 22:25) "the rainy themes lost lightning?" - only in the Chase, which never had it: the
Mill draws its lightning itself, apart from drawWeather, so the Chase took the rain and not the
storm when it took the themes. Oj (22:27) "You shall": drawBackdrop draws drawLightning over the
sky down to the ground line, after the clouds and before the mountains, so the bolt comes down
behind them and the flash lights the sky alone. It runs on the effects' time, as the weather does,
so a rainy theme strikes six times a minute, a strike flickering for 1.5 seconds; the Mill's strike
three times in its 40 seconds. The bolt is in the theme's sunDisk, as in the Mill: Stormy Night's
pale blue, Toxic Waste's acid green.

**The crow's eyes** (Oj, 2026-11-10: "The crow after bumping to the wolf gets big eyes"). The crow
wore an X in place of its eye for the half second of its tumble and the second it flaps off shaken.
Three readings were shown beside it: both eyes wide for the whole of that, wide with the X drawn
inside them as it flies off, and the X through the tumble with the eyes going wide as it gets away.
Oj took the first. crowEyesWideAt pops the eyes past full size in 0.08 s and settles them by 0.2 s,
each a white disc on a rim of ink with a pinpoint pupil, the far one coming out from behind the head
as they widen; they shrink back to size over the 0.3 s around the end of the shaking. The frames
before the hit, after the shaking and the stump start are unchanged; the X is drawn nowhere.

**The duck walks off** (Oj, 2026-11-11: "shortly after the duck gets inflated it grows legs and
swiftly walks away"). The duck only ever went flat, so two readings were shown: it fills up again
and then grows legs, or it grows legs flat and leaves that way. Oj took the first, with the duck
lying flat about half a second longer than shown. Its refill moved from 0.624 to 0.65
(k_duckRefills), 0.6 s after the wolf comes to rest. A first try at 0.6 had it fill while he was
still tumbling. It fills over 0.015, the air rushing in at first and swelling it a little past full.
Its legs pop out from 0.668 over 0.008, a back ease out that takes them a tenth past their length.
From 0.678 it walks off to the left at 240 units a second (k_duckWalk), up to speed in a tenth of a
second - faster than the hedgehog's 160. Each leg is a stroke from a hip under the body to a webbed
foot, in the beak's colors, the far one in the shade and behind the body. A foot swings 6.5 units
either way and is lifted 3.5 as it comes forward, which matches a stride of 26 units (k_duckStride)
in a frame wide enough for closeness 1. The body dips 1.4 units as the feet change over and rocks
0.08 rad. The air streaks come from DuckMotion airOut, which the flattening alone sets, so the
refill shows none. Frames before the refill are unchanged.

**Summer Sunset's figures lighter** (Oj, 2026-11-11: "Make the wolf, hare, butterfly, tree lighter,
apple, ball more vibrant"). Two readings were shown. In A the four were 0.08 L lighter and the apple
and ball went halfway to daylight's colors. In B they were 0.14 lighter and the apple and ball took
daylight's colors. Oj took B for the wolf, the tree and the apples, and A for the ball and the
butterfly. His pick left the hare out, and it took B with the wolf. Chroma follows L, so the browns
and greens keep their color. The coat details rise with the fur; the near-white teeth and tail stay
as they were. The solver had set the wolf and hare exactly 0.15 from the meadow, which is why they
were dark. Lifted, they stand 0.10 and 0.11 from it, and only a near-white wolf would stand 0.15 off
it again on the light side. The apples stand 0.19 from the trail and the ball 0.145, where both
stood at 0.10. treeLeavesBase and treeTrunk are the Mill's pines as well, so those lighten too, and
the far hills' trees are the crown hazed. The generator holds the change as OVERRIDES 'SummerSunset'
and THEME_EDITS for the two shared fields.

**Midnight Fantasy's boot, toadstool and crow** (Oj, 2026-11-11). Oj asked to check every theme for
figures and props that read dark or dull: "Even on the night themes - they are well lit always". A
proposal relit every theme's objects from Fresh Spring's colors. Oj took three objects from it, all
in Midnight Fantasy: "boot, mushroom and crow - and the crow not all the way, just to reveal
details". The boot keeps its palette's blue at daylight's lightness (646795, 404266, 24253D). The
crow went first to L 0.34 from its 0.15, which showed its wings but left it as dark as the hills;
then (Oj, "Make the crow lighter so it's visible on the hills and sky") to 0.49 for the body and
0.42 and 0.38 for the wings (585C87, 454972, 3B3E67), in the palette's navy. That stands at least
0.12 from the night sky (L 0.22) and the hills behind it (0.28 to 0.30). The generator holds these
as OVERRIDES 'MidnightFantasy'. Nothing else of the proposal is applied.

Then (Oj, 15:19) "Midnight Fantasy: darker purpleish wolf, calmer frog". Our wolf's coat is 0.15
darker and a purple of chroma 0.06 at hue 300 (light 807399, coat 74678D), where it was a near gray
at 0.025; its belly is A197B5. It stands 0.12 from the meadow and 0.19 to 0.23 from the hills and
mountains, where it stood 0.25 and more. The other couple's black wolf is 0.15 darker too (light
5A5462), to stay 0.12 below ours; it stands 0.05 from the meadow and 0.10 to 0.15 from the hills and
mountains. The frog keeps its mint at about half the color (light 93C8B8, dark 689285, belly
E4F4F0), chroma 0.06 where it was 0.12.

Then (Oj, 15:30) "calmer mushroom - mushroom shouldn't be more vivid than the apple". The toadstool
had taken daylight's red (E1474D, L 0.62, chroma 0.19), brighter and stronger than Midnight
Fantasy's own apple (BF4648, L 0.56, chroma 0.156). Its cap is B14E4D (L 0.55, chroma 0.13) over
7E2F31, just below the apple on both counts, and its spots and stalk are 0.08 down from white
(DED6D6, D5CAC3, B5A692), so the cap does not glow.

**Gaps fixed in the other themes** (Oj, 2026-11-11: "Now regen others, with not 'as by day' but to
fix gaps"). A second proposal keeps every color as its theme has it, except an object with a gap. A
key color below L 0.40 and 0.10 under Fresh Spring's reads as black; it is lifted toward Fresh
Spring's lightness, no further than its background allows. An object whose color is what it is -
toadstool, ball, duck, peel, butterfly, frog, apple - is brought from under 60 % of Fresh Spring's
chroma to 70 %. Anything short of its contrast target is lifted until it reaches it. A toadstool's
cap or a ball's red is never more vivid than the theme's apple. Oj takes the proposal theme by
theme.

Toxic Waste ("+tuft obstacle (toxic green)"): the ball's colors are back, and the crow is lifted
from L 0.22 to 0.48 (56624F, wings 465140 and 3C4835), where it stood 0.01 from the sky. The tuft on
the trail wears the theme's toxic green (blades 3B9119, 4CB325, 5ED731); its blades were near black.
Steampunk ("+mushroom +apples"): the boot is a step lighter (6E4736). The apples are at 70 % of
daylight's red (C86553 over 8E4133) and the toadstool's cap just below them (C06556 over 874134);
both were at under half the red. The generator holds these as OVERRIDES 'ToxicWaste' and
'SteampunkAdventure'.

**Everything else well lit** (Oj, 2026-11-11: "Everything else as in Chase well lit, go!"). Every
theme but Fresh Spring, Vintage Noir, Midnight Fantasy, Toxic Waste and Steampunk takes the first
proposal, as its sheets showed it. A figure or prop starts from Fresh Spring's color, tinted toward
the theme's sky, at full color except in Paper Sketch. It then takes the smallest shift that
reaches its contrast target, never more than 0.10 darker; the black wolf stays 0.12 below ours, and
the coat details rise with the fur. The vibe themes' colors keep their hue at no less than
daylight's lightness. The OVERRIDES stay as they are - the snow, the toxic reds, Summer Sunset's
picks - and so do the petals. 19 themes and 1,872 colors change.

The tree a branch run ends at was drawn from the shared treeLeavesBase and treeTrunk, which are also
the Mill's trees, and from crownLight and crownMiddle, which are also the far hills' trees. Lighting
it there would have lit those too. ChaseTheme gains treeCrown, treeCrownLight, treeCrownMiddle and
treeBark beside treeBarkShade and treeBough, and drawBranchTree reads those six. Each theme's new
fields start as its old tree. In the 19 they take the proposal's lit tree: daylight's green and
brown in the theme's tint, unless the theme's own is lighter, as blossom, frost and autumn are. A
theme that sets its greens keeps their hue, and Summer Sunset keeps its picked tree. The patch of
grass on the trail is lit the same way.

Short of the targets afterwards: the black wolves at night (0.08 to 0.14), Summer Sunset's wolf,
High Noon's brown hare (0.13) and frog (0.10). Where a mid-tone meadow left only a lift, figures
went very light: Underwater Realm's wolf and gray hare near white, Twilight's wolf, High Noon's frog
a pale lime. At night the black wolves are a mid gray.

Then (Oj, 16:32) "calm the fresh spring green". Three shares of the color were shown: 80 %, 65 %
and half. Oj asked for a pick and took 80 % ("apply A"). It takes the acid edge off and still reads
as spring; 65 % turned sage, and half came close to Cherry Blossom's gray-green. Every green of
Fresh Spring keeps its lightness and hue at 80 % of its chroma: the meadow (hillTop 8AD77A,
hillBottom 519C4F), the trees (treeLeavesBase 448C47, with the far hills' and the branch run's
crowns), the reeds and lily pads, the grass, the tufts' blades, the daisy and apple leaves and the
stump's sprout. The meadow and the trees are the Mill's too, so its hills and pines calm with them.
The trail, the frog and the props are unchanged. The runners stand 0.27 to 0.36 from the calmer
meadow, the frog 0.17. The generator holds it as THEME_EDITS and OVERRIDES 'FreshSpring'.

Then Oj asked for a name, free to take any of the three shares with it, and took the pick whole
("And conveniently Fresh Spring is a default theme. Do both"): 65 %, named Clear Day. At 65 % the
green is a calm daylight green rather than spring's, and the name says so. Every green listed above
is at 65 % of its chroma, lightness and hue kept: the meadow (hillTop 95D389, hillBottom 5E995C),
treeLeavesBase 518952, the reeds 6D8857 and lily pads 71AC79, and the Chase's crowns, grass,
blades, leaves and sprout. The runners and the frog stand within 0.02 of where they stood at 80 %.

**The theme is ClearDay, named "Clear Day".** The struct, its `.name`, the allThemes entry and the
mill icon's k_iconTheme carry the new name. A pick stored as "Fresh Spring" is not found by name,
so the showcase opens in the first theme, which is this one: the stored pick lands where it was
without a shim. The icon reads only the mill's own colors, which the calmer greens leave alone.
The generator holds it as THEME_EDITS and OVERRIDES 'ClearDay', and its theme orders name ClearDay.

**Steampunk's stump in dark walnut** (Oj, 2026-11-11: "Make the stump bark in steampunk darker
much"). The bark is 483013 over 2A1904, L 0.33 and 0.23, where it stood at 0.69 and 0.56. A
walnut at the verge's own lightness (0.45) would melt into it, so the bark goes below it: 0.13 from
the rust verge on its lit side and 0.23 on its shaded side. The sawn top (D8B888) stands out pale
against it. The signpost's post and the apples' stems take bark and barkShade too, and go dark with
the stump, the apples on the branch run's tree included. The rest of the theme's wood stays aged
oak. The generator holds it as OVERRIDES 'SteampunkAdventure'.

Then (Oj, 21:30) "Make the other tree trunks this color". Every Steampunk trunk is the stump's
walnut. treeTrunk is 483013: the Mill's pines, and the Chase's far hills' trees, hazed there. The
branch run's tree is treeBark 483013 over treeBarkShade 2A1904, and its bough 342008, a third of the
way from the shade to the bark as its red one stood. The Mill's trunks stand 0.13 from the hills'
top, where the red stood at 0.09. The generator holds treeTrunk in THEME_EDITS and the branch run's
tree in OVERRIDES 'SteampunkAdventure'.

**The daze stars wear a thin gray outline** (Oj, 2026-11-11: "the yellow stars when the wolf is
unconscious are not enough pronounced against the far mountains"). By day the hazed mountains and
hills behind the stars stand at L 0.69 to 0.80, close to the stars' own 0.88, and Sahara Heat's sky
is yellow as well. Each star is stroked in DazeStarEdge (83868C, L 0.62), 1.4 units wide under its
fill, so 0.7 units show. The outline takes the fill's opacity and fades with the daze. Oj took the
thin outline ("thin") over one at 2.4 units, an amber one, and larger stars in a deeper gold, which
were still lost on Sahara Heat. Its first color was Ink (1B1D22), the X eyes' near black; asked
for lighter twice, Oj took D, the lightest gray that still parts the stars from Sahara Heat's sky.
A paler gray (9C9EA5) was mostly lost by day, and the palest (B4B7BE) left the stars nearly as
they were without an outline.

**Lunar Eclipse's stumps and tuft** (Oj, 2026-11-11: "Give the stumps in lunar eclipse the trunks
color, make the obstacle grass tuft gray", then "grayer, darker trunks and stump"). The stump's bark
is the branch run tree's trunk, and both are a gray brown: 493B34 over 291F1B, with the branch
342823. The trunk stood at 7D4B33 over 542F23 and the stump at a redder 8B5641 over 5C372D. The
gray brown is 0.10 darker with 30 % of the color, the middle of three steps shown. The signpost's
post and the apples' stems share bark and barkShade and move with it.

The patch of grass on the trail is a gray with a hint of green (Oj: "give the tuft a hint of green,
and use the same color for the tree foliage"): its blades keep their lightness at chroma 0.035 and
the greens' hue (144), 697A68, 80927F and 9DAF9B. The branch run tree's crown wears the same gray
green at its own three lightnesses: treeCrown 6D7F6C, treeCrownLight 7F917E, treeCrownMiddle
748673. The generator writes well_lit.json after OVERRIDES, so these picks are in Lunar Eclipse's
entry there.

**Twilight's tuft and foliage** (Oj, 2026-11-11: "On twilight the tuft and foliage
grayish-purpleish-greenish"). A green and a purple lie nearly opposite each other, so a mix of the
two passes through gray toward teal. Four gray tints were shown instead, each at chroma 0.04 and
each tone's own lightness: hue 160, 200, 240 and 280. Oj took the first, a gray green that the
purple light around it tints: the tuft's blades 617C6D, 789484 and 94B1A1, the branch run tree's
crown 658171, 769382 and 6C8878. They are in Twilight's entry of well_lit.json.

**Steampunk's rake in walnut** (Oj, 2026-11-11: "dark the rake in steampunk"). The handle is the
stump's and the trunks' walnut, 483013 over 2A1904, and the tines a dark brass, 58441C. They were a
light tan (E9B47A over C2925C) and brass (C9A04A), which stood pale against the hazed mountains when
the rake swings up. The trail sits near L 0.54, so a darker rake has to go well below it to read;
the walnut stands at 0.33. Where the handle crosses Steampunk's dark wolf it shows less. Two more
steps were shown beside it, lighter (5F482E) and darker (2E2113). The generator holds it as
OVERRIDES 'SteampunkAdventure'.

**Winter Night's stump and tuft** (Oj, 2026-11-11: "Winter night grayer stump, icy white tuft").
The whole stump keeps its lightness at 30 % of its color: bark 716259 over 4A3F39, the sawn top
C5BBAF, the rings 998D82. The middle of three steps shown, half and a tenth of the color beside
it. The signpost's post and the apples' stems take bark and barkShade, so they gray too. The patch
of grass on the trail is icy white with a hint of green ("a hint of green to the tuft"), at the
greens' hue (144) and chroma 0.035 to 0.016 from its darkest blade to its lightest: B7CAB6, D3E3D3
and EFF8EE, 0.12 to 0.27 lighter than the gray trail. Its first white took the butterfly's blue
(B1C8D9, D0E1ED, EEF6FD). Both picks are in Winter Night's entry of well_lit.json.

**Midnight's tree and stumps darker** (Oj, 2026-11-11: "In midnight darker trunks, stumps and
foliage"). The branch run tree and the stump had been lit as by day, and stood out of the near
black night. Each of their colors is 0.18 darker, with its color shrinking with its lightness:
the trunk 3D2310 over 190B04, the branch 251307, the crown 1F541E, 296627 and 235B20, the stump's
bark 492D1B over 211209, its top 998064 and rings 70563B. The middle of three steps shown, 0.10
and 0.26 beside it. The signpost's post and the apples' stems take the stump's bark and go dark
with it. The far trees were near black already. The picks are in Midnight's entry of
well_lit.json.

Then (Oj, 23:04) "On stormy and calm nights darker stumps, trunks and foliage". The two themes held
the same tree and stump colors, and both take Midnight's step, 0.18 darker: the trunk 3D240F over
190B04, the branch 241306, the crown 1F541D, 276725 and 225C1E, the stump's bark 492E1A over
201208, its top 988163 and rings 70563A. Their far trees, a dark gray and teal, are unchanged. The
picks are in both themes' entries of well_lit.json.

**Every trunk is the stumps' bark** (Oj, 2026-11-11: "Now all the trunks can reuse the stumps
colors, the trunk color retires"; asked which, all of them, with the branch in the darker tone).
SceneTheme loses treeTrunk, and ChaseTheme loses treeBark, treeBarkShade and treeBough. The branch
run's tree is drawn in bark over barkShade, with its branch in barkShade. The far hills' trees take
bark, hazed, and the Mill's pines read chase.bark. SceneTheme holds 42 colors before `chase`. The
bark stays in ChaseTheme beside the stump, so the Mill takes its trunks from the Chase's colors.
Where a theme dresses its stumps in its vibe, its trees follow: Magic Forest's trunks are purple,
Neon City's slate, Cyberpunk's violet, Underwater's teal and Midnight Fantasy's blue. High Noon and
Arctic Dawn lose their red trunks, and Midnight's and Lunar Eclipse's near black far trees show
their bark. The generator no longer names the four fields - chase_fields, OVERRIDES, THEME_EDITS and
well_lit.json - and write_themes.py drops the treeTrunk lines of the base it starts from.

Calm and Stormy Night then took back their old trunk color (Oj: "on calm and stormy nights take
before colors", then "the one from before trunk"): their bark is the gray 3C3232 that treeTrunk
held, over 1C1616, a step as far down as their tree's shade stood. Their far trees and the Mill's
pines look as before, and their apple tree, stumps and signpost post are a dark gray. One bark can
hold only one of their two old colors; the other was the tree's brown, 3D240F over 190B04.

Twilight and Midnight took theirs back the same way ("take these two too"). Twilight's bark is the
mauve gray 503C46 over 2D2027, Midnight's the near black 140F1E over 010102, each over a shade a
step as far down as its tree's stood. In Midnight the stump is a silhouette whose pale top reads.

**Trunks are drawn as stumps** (Oj, 2026-11-11: "reuse stump drawing code for trunks - a stump is a
trunk with a slice added"). TrunkSprite's drawTrunk is the stump's body - its flared roots, its bark
shading across and its grooves - drawn at the stump's 11 units either side and scaled to the half
width asked for. drawTreeStump is drawTrunk at 11 by 20 and the slice: the sawn top, the rings and
the sprout. The branch run's tree, the far hills' trees and the Mill's pines draw their trunks with
it; FirTreeColors gains trunkShade for the pines. Shown first with the stump's grooves at full
strength, they read too busy on the pines, and Oj asked for them "either without the grooves or with
barely seen", then "even less visible grooves on the whole trunks". Then (23:44) "if they be a curvy
fill pattern they may be pleasant to look": straight grooves read as ruled on, which was the reason
to hide them. Shown wavy lines, fissures, wavy lines broken into segments in three or four lanes,
and those with their x varied, Oj asked for a pick and took E: three lanes of wavy segments, 10 to
20 units long with gaps of 2.5 to 6, each one S-curve, nudged up to 2.5 off its lane. They are
barkShade at 30 % of its alpha on every trunk, so drawTrunk takes no strength. pseudoRandom seeds
them by lane and segment, never by place, so a trunk's grooves hold still as it scrolls.

**Clear Day's land darker** (Oj, 2026-11-12: "Clear Day: overall darker land"). The meadow and hills
(hillTop 76B36A, hillBottom 407B3F), the trail (9FA957), the pebbles (8A9241) and the grass (41773F,
its dark blades 396637) are each 0.10 darker in lightness, their color kept; the middle of three
steps shown, 0.05 and 0.15 beside it. hillTop and hillBottom are the Mill's hills as well, and the
far hills are hazed from them. The runners stand closer to the meadow: the wolf 0.16 and 0.26 where
it stood at 0.24 and 0.35, the hare 0.13 and 0.14 where it stood at 0.17 and 0.21. The tuft on the
trail stands 0.16, 0.09 and 0.06 from it with its dark, middle and light blades. The generator holds
the meadow in THEME_EDITS, the trail and pebbles in WORLD_EDITS and the grass in OVERRIDES
'ClearDay'.

Then (Oj, 00:09) "darker sky": skyBottom 94CFDE and, after "darker skytop" (00:12), skyTop 3789BC,
each the middle of three steps with its color kept - the foot 0.10 darker in lightness, the top
0.20, so the sky deepens toward the zenith. The sky is the Mill's as well, and the Chase hazes its
mountains, far hills and their trees toward it, so they darken with it. THEME_EDITS 'ClearDay' holds
both.

Then (Oj, 00:14) "lighter bottom sky, darker mountains". The mountains were hazed 0.75 toward
skyBottom, so a lighter skyBottom lightened them more than darker clear colors could darken them:
at the middle step the drawn mountains came out lighter than before, and even near black ones only
0.03 darker. Two drawing changes were shown - the mountain tops hazed toward the sky at their own
height, or a weaker haze - and Oj took the weaker ("+weaker haze"). The mountains take
k_mountainHaze, 0.6 of skyBottom, in every theme, where their distance would give 0.75; the far
hills keep the haze of their distance. Clear Day's skyBottom is AAE6F5, 0.07 lighter, and its
mountains 34779D and 00487C, 0.10 darker. With the weaker haze the mountains stand nearer the gray
wolves in a few themes: measured against the middle of the mountains, our wolf is 0.13 in Clear Day,
0.12 in High Noon and 0.14 in Vintage Noir, and the black wolf 0.14 in Underwater Realm and 0.10 in
Winter Night. The generator hazes the mountains it measures at MOUNTAIN_HAZE, 0.6, and holds Clear
Day's in THEME_EDITS and OVERRIDES.

Then (Oj, 00:28) "gray reddish path": Clear Day's trail is B69A93 and its pebbles 9F847D, each at
its own lightness with chroma 0.035 at hue 35, where they were a yellow olive. The middle of three
tints shown, 0.02 and 0.05 beside it. WORLD_EDITS 'ClearDay' holds them.

Then (Oj, 00:35) "Darker lawn and hills in High Noon": High Noon's hillTop is 4F7000 and its
hillBottom 70CD71, each 0.10 darker in lightness with its chroma and hue kept, the middle of three
steps. They are the meadow the runners cross, the Chase's far hills under their haze and the Mill's
hills. The grass, dark already at 386516, stays. Against the darker meadow the gray wolf's light and
shade are 0.19 and 0.16 off it, where they were 0.17 and 0.21, and the brown hare's 0.19 and 0.16,
where they were 0.13 and 0.12. THEME_EDITS 'HighNoon' holds both.

Then (Oj, 00:42) "Darker paper sketch lawn": Paper Sketch's hillTop is 829582 and its hillBottom
6E826E, each 0.10 darker in lightness with its chroma and hue kept, the middle of three steps. The
far hills are hazed from the same two colors and the Mill's hills are drawn with them, so both
darken with the lawn. The runners stand against the far hills: measured on the drawn frame, the gray
wolf's light and shade are 0.15 and 0.27 off them, where they were 0.20 and 0.33, and the brown
hare's light and fur 0.14 and 0.19, where they were 0.20 and 0.24. THEME_EDITS 'PaperSketch' holds
both.

Then (Oj, 00:53) "Paper sketch: darker sky top, a bit more vivid apples, duck and ball", and (00:54)
"a bit darker wolf", shown together in three steps, the middle one put in. The sky top is D4CFC1,
0.10 darker in lightness and darker than the sky's foot, so the sky deepens toward the zenith. The
apples, the duck and the ball's red, blue and yellow keep their lightness and hue at 1.4 times their
chroma; the ball's white stays. The gray wolf's light, shade, coat, far side, dark and belly are
each 0.08 darker - its light 69696A - which sets it 0.22 off the far hills, where it was 0.15.
THEME_EDITS 'PaperSketch' holds the sky top, well_lit.json the props and the wolf.

Then (Oj, 01:02) "More vivid apples, banana, duck, darker rake", in Paper Sketch: the apples, the
banana's peel and its shade and the duck at 1.6 times the chroma they had, lightness and hue kept -
the apple D35F49, the peel EDD795, the duck F6DB74 - and the rake's handle, its shade and its metal
0.10 darker, the handle 786552. The middle of three steps; the ball keeps the red it shared with the
apple, BA7263. well_lit.json holds them.

Then (Oj, 01:07) "Darker land in magic forest", read as Clear Day's land was: the lawn and hills
(hillTop 006D00, hillBottom 70CD71 - the far hills and the Mill's hills with them), the trail
5F702D, the pebbles 4F5F1B, the grass 004600 and its dark blades 003B00, each 0.10 darker in
lightness with its chroma and hue kept as far as the gamut allows, the middle of three steps.
Measured on the drawn frame, the brown hare's light is 0.15 off the far hills, where it was 0.19,
and on the darker trail the hare's light is 0.21 off it, where it was 0.14, and the gray wolf's
shade 0.14, where it was 0.19. THEME_EDITS, WORLD_EDITS and OVERRIDES 'MagicForest' hold them.

Then (Oj, 01:14) "darker bottom hills, lighter (than the lawn) path": Magic Forest's hillBottom is
50AD52, 0.10 darker again, so the lawn runs from L 0.53 under the trail to 0.65 at the frame's foot,
and the trail is A4B873, at L 0.75 with its chroma and hue kept, lighter than any of the lawn; the
pebbles 92A562 keep their step below it. The middle of three pairs (the foot 0.05, 0.10 or 0.15
darker with the trail at 0.72, 0.75 or 0.78). On the light trail the brown hare is 0.12 off it and
0.14 off the far hills, short of 0.15; the gray wolf is 0.18 off the trail.

Then (Oj, 01:21) "Magic forest: darker rake": its handle 915FAA, the handle's shade 6E4184 and its
metal A891D7, each 0.10 darker in lightness with its chroma and hue kept, the middle of three steps.
well_lit.json holds them. Then (01:25) "Darker metal": the metal is 6C5697, 0.20 darker again, at L
0.50 between the handle (0.57) and its shade (0.46); the middle of 0.10, 0.20 and 0.30.

Then (Oj, 01:28) "Tuft with colors of hedgehog": Magic Forest's trail tuft takes the hedgehog's own
colors - its dark blades the dark spines 7B6CAD, its middle blades the light spines 9A88D8 and its
light blades the ear D0B9C9. Shown beside the spines alone (a tone between them for the middle
blades) and the spines with the face F2D8EA. Against the light trail the blades stand 0.25, 0.22 and
0.16 off it. well_lit.json holds them.

Then (Oj, 01:33) "make the bunny pink": Magic Forest's running hare, the brownHare, is pink - its
light CC809E, fur BD7290, shade AB627F and belly F2D1DD, each at its own lightness, at hue 355 with
chroma 0.10 (the belly 0.04); the middle of 0.07, 0.10 and 0.13. Its ears' insides, nose, mouth,
whiskers and tail stay. The pink stands 0.19 off the far hills and the trail, where the brown stood
0.14 and 0.12. well_lit.json holds it.

Then (Oj, 01:38) "For the mill wings frame use the stump and its groove color - mill wings frame may
go": SceneTheme's millWingWood and millWingWoodStroke are retired, and the Mill draws its wing
frames in the stumps' bark, outlined in barkShade - the color the grooves are drawn in, at full
strength. Every theme's Mill changes; the Chase does not. The SceneTheme position comments move down
two from millWingFabric on, and colorsNum() is 40 + ChaseTheme::colorsNum(). The most visible
changes: Steampunk's white frames turn its dark brown, Vintage Noir's and Midnight's turn near
black, and the vibe themes' frames take their wood - Magic Forest purple, Neon City and Cyberpunk
their slate and violet.

Then (Oj, 01:49) "On summer sunset make the bark darker": bark 75441D and barkShade 48260C, each
0.10 darker in lightness with its chroma and hue kept, the middle of three steps - its stumps, every
trunk, the signpost's post and the Mill's pines and wing frames with them. well_lit.json holds them.

Then (Oj, 01:56), with a painting of a golden autumn afternoon - a white cow by a river, a wooden
windmill and water wheel, golden hills and amber trees under a blue sky with golden clouds: "That's
a true warm orange fall". Warm Orange Fall was a dusk theme - a brown sky over near-black green
hills and a near-black mill - and is repainted after the picture, from colors sampled off it. The
sky runs from a soft blue AFC4CE to gold F0C484, with peach clouds and a pale sun. The lawn and
hills are golden, D59631 over A86A1E; the mountains are drawn the picture's lavender gray (clear
colors 3C74FC and 2860E8, hazed); the trees are amber, BB7A26 with D99B30 and A5651F; the river a
pale blue gray; the mill weathered wood, a gray brown house under a brown roof, with canvas sails;
the bark a gray brown 7A6450; the reeds and the foreground grass golden brown; the falling leaves
amber.

The figures and props were lit for the dark land, so they take Golden Hour's, which are lit for a
golden day, with three changes measured on the drawn frame: the gray wolf 0.08 darker (light
6C6C6E), off the lavender mountains by 0.17; the brown hare a deeper red brown (light 915E40), off
the golden far hills by 0.17; the gray hare 0.10 darker. The trail is Golden Hour's sandy D2C272,
which its props were measured on. A bluer sky (88AAC4 over EECC94) was tried and set aside for the
warmer one; it is on the sheet. THEME_EDITS 'WarmOrangeFall' holds the SceneTheme fields and
well_lit.json every Chase color.

Then (Oj, 02:13) "For the blades outline use the groove. If after that there are no other uses, drop
the field": the Mill's sails are outlined in barkShade, and millWingFabricStroke, read nowhere else,
is retired. The position comments after millWingFabric move down one more, and colorsNum() is 39 +
ChaseTheme::colorsNum(). Every theme's Mill changes a little; the Chase does not.

Then (Oj, 02:21) "On Cherry Blossom make the path light gray": the trail is CDCED0, a neutral gray
at L 0.85, where it was a pink D3B5BB at 0.80, and the pebbles A6A7AA keep their step below it; the
middle of 0.80, 0.85 and 0.90. The runners stand further off it (the gray wolf 0.25, the hare 0.24,
from 0.20 and 0.19). WORLD_EDITS 'CherryBlossom' holds them.

Then (Oj, 02:35) "In Clear Day, make mountains warmer": the mountains' clear colors turn from blue
to mauve, 895C93 over 612C6C - each at its own lightness, hue 320, chroma 1.1 times - and the haze
toward the pale cyan skyBottom draws them a lavender. Shown beside a lavender (hue 290) and a rose
(hue 20), which the haze grays out. The gray wolf stays about 0.10 from them, as it was; the hare
0.14. Then (02:42) "C, less color": the rose at half its chroma, 886565 over 603A3A, which the haze
draws a soft gray (90A4AD); the middle of 0.75, 0.5 and 0.25 of it. The gray wolf stays 0.10 from
the mountains, the hare's light 0.11. OVERRIDES 'ClearDay' holds them.

Then (Oj, 02:48) "On Clear Day make the sun glow white": sunGlow is white FFFFFF at its alpha 64,
where it was a yellow FFF078 - the Chase's glow round the sun, and in the Mill the sky's glow and
the sun's light on the river. Shown beside an ivory FFF9E8 and a stronger white at alpha 96.
THEME_EDITS 'ClearDay' holds it.

Then (Oj, 02:58) "Lets try to adorn the Sun with an outer glow", and of three mockups "A", then
(03:03) "B": the Chase's sun disc is drawn with an OuterGlow layer under its fill, in sunDisk at
0.75 opacity, reaching 18 units round its 24-unit radius - a soft ring inside the wide sunGlow, in
every theme (the moon of the night themes too). A (10 units, 0.9) was a tight bright rim, C (30
units, 0.6) a wide faint corona. The Mill's sun, which has its rays, is unchanged.

Then (Oj, 03:07) "Make sure sunCorona1 and sunCorona2 are equally visible": the Mill draws 16 rays
round its sun, the even ones in sunCorona1 and the odd ones in sunCorona2, and in most themes one
set all but vanished - Golden Hour's second set stood 0.014 off the sky (OKLab dE, median over the
ray as drawn) against the first's 0.055, Winter Night's and Midnight's 0.034 against 0.17 and 0.19,
Sahara Heat's the other way round. Measured with each set drawn alone over the sky drawn without
rays, each theme's pair now meets at the mean of the two, mostly by alpha with the color kept;
where full alpha fell short, the color moved away from the sky in lightness - one set in each of
High Noon, Cherry Blossom, Sahara Heat, Arctic Dawn, Steampunk, Magic Forest, Neon City (its deep
pink FF1493 now a light pink FFC3FF), Cyberpunk Night, Underwater Realm, Lunar Eclipse, Twilight and
Midnight Fantasy. Arctic Dawn's second and Underwater Realm's second could not reach the mean, so
the first set meets them. Every pair is within 8 % of each other. Shown beside meeting at the weaker
(A) and at the stronger (C, which the gamut cannot reach in several themes). The four themes outside
allThemes are untouched. theme_edits.py's SUN_RAYS holds the pairs.

Then (Oj, 03:22) "In the Cyberpunk night make the Tuft magenta": the trail tuft's blades are BB1CB5,
D640CF and F762EF, each at its own lightness, hue 330, chroma 0.24 - the middle of 0.16, 0.24 and
the gamut's edge (about 0.30). They stand 0.30 to 0.35 off the trail. well_lit.json holds them.

Then (Oj, 03:27), with a screenshot of Golden Hour's Mill: "Those rays are invisible". Equal, the
pairs had met at the mean of two faint sets in a dozen themes - Golden Hour, Sahara Heat, Warm
Orange Fall and Paper Sketch at about 0.035, Winter Frost 0.04, Summer Sunset 0.045. Both sets of
every theme under 0.11 are lifted to it, alpha first; a ray already at full alpha moves its
lightness whichever way reaches 0.11 sooner - lighter where the sky allows, darker where a light ray
over a light sky cannot get lighter (Golden Hour's second set an amber D7A139, Warm Orange Fall's
D59F57, Steampunk's and Magic Forest's a khaki gray). Shown beside floors of 0.08 and 0.14. Twelve
themes change; every pair stays within 10 % of each other. The footnote states the floor.

Then (Oj, 03:46) "make the stump thump as they pass", and of three mockups "C": the roadside tree
stump bounces as the boulder, the banana peel and the apple do - hopAt's three hops, small after the
hare, high after the wolf, small again - drawn through hopping, its shadow shrinking as it lifts. A
(a squash with a lift of 0.15) and B (0.4 of the lift, half the tilt) were the quieter readings. The
crow's stump stays still.

Then (Oj, 03:54) "The far mountains are big and flat. Suggestion: distribute them into two layers",
then "let's move one new layer closer that the old one and the other one further" and "two new
instead of the old one". Of the first mockups: "a but the far mockups looks jaggy compared to the
serene old ones" - they gave each range waves of its own. Rebuilt from the old range's
k_mountainWaves and seen in motion, "raise it along a", and of those, "1". The one range at 0.12 of
the camera's speed, hazed 0.6, is two MountainRange: k_farRange at 0.07, period near 2000, the waves
1.15 times as tall and 1.0 on in phase, its middle line 70 units above 0.6 of the height, hazed 0.7;
k_nearRange at 0.18, period near 1500, 0.7 as tall and 2.3 on in phase, its middle line at 0.625 of
the height, hazed 0.55. The near range is drawn over the far one. A near haze under 0.55 lets Warm
Orange Fall's blue clear colors through. A wolf's head stands against the near range, a little
closer to it by day: Clear Day 0.11 to 0.09, High Noon 0.13 to 0.11, Vintage Noir 0.14 to 0.13. The
generator measures against 0.55.

Then (Oj, 04:55) "On Summer Sunset make the rakes darker": rakeHandle, rakeHandleShade and rakeMetal
0.10 darker in OKLab, chroma and hue kept - B of -0.05, -0.10 and -0.15. The handle is A26A36 (L
0.67 to 0.57), its shade 7D4B21, the metal 63656D (L 0.61 to 0.51). The metal stands 0.12 off the
drawn trail (82886F), where it stood 0.05. The handle, lighter than the trail before, sits just
under its lightness now and stands 0.09 off it on its orange, where it stood 0.10; C would have
taken it to 0.13. well_lit.json holds them.

Then (Oj, 05:04) "move the near mountains further away": shown in motion at 0.16, 0.14 and 0.12 of
the camera's speed, each hazed at the share of its distance the near range had taken (0.85 of it) -
0.58, 0.60 and 0.63. At 05:11 "C and short down the far ones": k_nearRange is at 0.12, as far as the
one range before the two, hazed 0.63 where its distance gives 0.75. Its shape is kept, its period
fitted near 1500 at the new speed. A wolf's head stands up to 0.04 clearer against the paler range
by day; at night the contrast moves by 0.02 at most. The generator measures against 0.63.

Then (Oj, 05:17), of the far range lowered by 30, 60 or 90 units and shown in motion, "A":
k_farRange's middle line stands 40 units above 0.6 of the height, where it stood 70, so its peaks
come down 30 units with their shape kept and a little more sky shows between them. Scaling its waves
down instead - 1.0, 0.85 and 0.7 of their height against 1.15 - turned the range into a wall, the
big and flat look the two ranges were made against, and was not offered.

Then (Oj, 05:20) "Warm clear day sky bottom": skyBottom AAE6F5, a cyan at L 0.89, turned to hue 75
at the same lightness - B of chroma 0.025, 0.045 and 0.065, ECD7BA, a warm cream. Everything hazed
toward it follows: the mountains go a pinkish beige, the far hills a yellower green, and the sky's
middle a grayer blue where the gradient crosses from skyTop. A wolf's head stands 0.12 off the near
range, where it stood 0.10. The hare comes nearer the warmer far hills, 0.09 where it was 0.12. The
Mill's rays barely move, being high in the sky, and stay about 0.18 off it.

Then (Oj, 05:26) "In High Noon too": skyBottom ADD8E6, a light blue at L 0.86, turned to hue 75 at
the same lightness - B of chroma 0.025, 0.045 and 0.065, E2CCB0. High Noon's mountains are blue, so
hazed toward the cream they go a gray; the far hills go a yellower green. A wolf's head stands 0.10
off the near range, where it stood 0.11, and the hare 0.08 off the far hills, where it stood 0.10.
The Mill's rays stay about 0.39 off the sky.

Then (Oj, 05:38) "take for lunar eclipse bark and groove colors from its water wheel": bark is the
wheel's spokes, millWheel 5E807F, and barkShade its rim, millWheel taken 0.2 toward black as
drawWaterWheel blends it - 4B6665. A teal gray where a dark brown stood (493B34 over 291F1B). With
them go the stumps, the branch run's tree and its branch, the far hills' trunks, the signpost's
post, the apples' stems, the Mill's pines and its wing frames. The signpost's board keeps bough.
well_lit.json holds them.

Then (Oj, 05:47) "use that color for the frog, butterfly, bird, mushroom leg, reeds heads": the
roadside's frog, butterfly, bird, toadstool stalk and reed heads take the bark, 5E807F, where each
was lit, and the groove, 4B6665, where each was shaded - frogLight and frogDark, wing and wingEdge,
birdBody and birdWing, stalk and stalkShade; reedHead, one color, the bark. The frog's and the
bird's bellies, the bird's beak and the toadstool's cap keep theirs. The bird and the frog stand
0.15 off the hills behind them, the reed heads 0.24. The Mill's reeds keep the theme's own reedHead.
well_lit.json holds them.

Then (Oj, 05:50) "the butterfly and toadstool leg lighter", and of +0.05, +0.10 and +0.15 "C": wing
and stalk 8AAEAD, wingEdge and stalkShade 769291 - the bark and the groove 0.15 lighter, chroma and
hue kept. The butterfly stands 0.28 off the hills behind it, where it stood 0.15. The frog, the bird
and the reed heads keep the bark itself.

Then (Oj, 13:04) "let's try to seamlessly connect the lawn and the hills by starting the hills from
the lawn's color". The far hills ran from hazed hillTop at 0.62 of the height to hazed hillBottom at
the ground line, where the lawn starts in its own hillTop, so a seam ran along the strip above the
trail - strongest in Winter Night, Cyberpunk Night, Magic Forest and High Noon (OKLab 0.39, 0.38,
0.32 and 0.30 apart). The hills' foot now wears the lawn's hillTop, clear. Three reaches were shown
on all 24 themes, and B went in: the lawn's color climbs to hazed hillTop at 0.62 of the height (A,
the whole hill), to hazed hillBottom at the hills' middle line, 0.70 (B), or to hazed hillBottom 20
units above the ground (C). A turns the hills into the lawn's color - Winter Night's snow,
Cyberpunk Night's cyan - and leaves Winter Night's wolf 0.04 off them; C reads as a band along the
foot. Against the hills at a wolf's head (50 units up) and a hare's (35), B takes Clear Day's wolf
from 0.15 to 0.12, Paper Sketch's hare from 0.15 to 0.11 and Summer Sunset's from 0.13 to 0.10, and
lifts Winter Night's wolf from 0.09 to 0.17.

Then (Oj, 13:38) "Make the Clear Day's lawn darker": hillTop 76B36A -> 58944C (L 0.71 -> 0.61) and
hillBottom 407B3F -> 225E23 (L 0.53 -> 0.43), chroma and hue kept - B of 0.05, 0.10 and 0.15
darker. The far hills' foot and the Mill's hills darken with them. The grass is the theme's own
41773F, so the tufts on the lawn stand 0.09 and 0.03 off it (OKLab, the near row and the far row),
where they stood 0.18 and 0.13. The wolf stands 0.13 off the lawn, the hare 0.13.

Then (Oj, 13:46) "Make the clear day's mountains and path less red": mountainTop, mountainFoot, the
trail and the pebbles keep their OKLab lightness and hue, with 2/3, 1/3 or none of their chroma
left - B put in: the mountains 886565 / 603A3A -> 786C6C / 4F4242, the trail E6B69A93 -> E6A89F9C,
the pebbles 9F847D -> 928986. The mountains are hazed toward skyBottom ECD7BA, a warm cream, so
even gray clear colors are drawn a beige; that warmth is the sky's. A wolf's head stands 0.15 off
the mountains, a hare's ears 0.08, where they stood 0.07.

Then (Oj, 13:52) "Make the wolf darker": the gray wolf's light, shade, coat, far, dark and belly
keep their OKLab chroma and hue, 0.05, 0.10 or 0.15 darker - B put in: light 778593 -> 5A6875,
shade 54606D -> 394551, coat 667481 -> 4A5864, far 4A5661 -> 303B45, dark 38434E -> 1F2934, belly
E6ADB9C3 -> E68E9AA4. The tongue, the mouth and the teeth keep theirs. The wolf stands 0.24 off
the mountains, 0.15 off the far hills, 0.16 off the lawn and 0.19 off the trail, where it stood
0.15, 0.09, 0.13 and 0.10. The other couple's black wolf stays darker, but only 0.09 off ours by
the light and 0.05 by the shade, where it stood 0.19 and 0.15; C makes the two alike.

Then (Oj, 14:30) "I was wrong about the air haze. The correct way is to apply skyTop and not
skyBottom": the mountains, the far hills, their trees and the fireflies are taken toward skyTop at
the shares they had - k_halfHaze and the two ranges' 0.7 and 0.63 stay. By day the mountains turn
the blue of the sky overhead, High Noon's a vivid one, and stand off the paler horizon; at night
they darken into the sky's top and show as faint outlines against its lower part. The runners were
solved against the skyBottom haze and keep their colors, so some now stand close to the layers
behind them (OKLab, analytic: the gray wolf against the near range's middle and against the far
hills' middle line, the brown hare against the hills). The night themes all gain.
- Clear Day's wolf 0.24 -> 0.06 and 0.15 -> 0.07.
- Vintage Noir's wolf 0.15 -> 0.01 and 0.18 -> 0.06.
- Magic Forest's wolf against the hills 0.20 -> 0.06.
- Summer Sunset's wolf 0.22 -> 0.10 and 0.11 -> 0.05, its hare 0.12 -> 0.10.
- Steampunk's wolf against the hills 0.23 -> 0.10.
- Cherry Blossom's wolf 0.18 -> 0.10 and 0.15 -> 0.08.
- Winter Frost's wolf against the mountains 0.18 -> 0.10, Arctic Dawn's 0.22 -> 0.13.
- High Noon's wolf 0.13 -> 0.12 and 0.23 -> 0.13.
- Sahara Heat's hare 0.15 -> 0.08, Golden Hour's 0.15 -> 0.11, Paper Sketch's 0.14 -> 0.11.

The generator hazes toward skyTop too; its runners are not re-solved.

Then (Oj, 20:28) the haze stays a blend toward skyTop: air takes away an object's color, all of it
and the blue the most, and adds its own blue, so a lit object turns bluer and a glowing one
redder; skyTop is mostly blue by day and near black at night, and a theme that is not of this world
states its own air with it. (20:52) Every number set by hand for the haze was judged against
skyBottom and is to be picked again: the hills' strength, the two ranges' shares and every theme's
clear mountain colors. The order taken: the hills' strength first, with the mountains in one
neutral rock; then the mountains by a rule, the air thinning with height; then the clear mountain
colors; then the figures measured again. Haze mockups show whole frames with the lawn and a near
tree (Oj, 21:22).

Then (Oj, 21:50) "0.25 is a most realistic match for a clear weather. Larger values may fit better
with rainy/snowy/dusty/foggy environments - it's a weather thing, and a scene may want to use a
larger value for a better main action separation so it's not a hardcoded const", and (22:09) on a
0 to 1 range, "where 0 means no haze at all (the air is not exist), and 1 means nothing is
visible, everything turns to sky top". SceneTheme::airHaze is that value, 0.25 by default and in
every theme for now, blended with the effects. It is the share at the scene's reference distance,
the far hills' in the Chase, and a layer x times that distance takes a x / (a x + 1 - a): the curve
k_halfHaze drew, now half skyTop at 3 hill distances in clear air rather than 1.3. The mountains
keep their 0.7 and 0.63 until their rule is picked; by distance alone clear air gives them 0.70
and 0.57. The weather themes' airHaze is picked after the mountains.

Then (Oj, 22:46) "there is a distracting stripe on the hills because of how they are drawn. Let's
make lawn's and hills ground one continuous gradient. Take the theme's hills bottom, the hills top,
and apply haze only to the top - then use the same gradient (with the same vertical reference
points) for the lawn and the hills both." The hills ran from hazed hillTop down to hazed hillBottom
at their middle line and back to the clear hillTop at the ground line, where the lawn started its
own hillTop to hillBottom: the dark middle was the stripe. meadowGradient now fills both, from
hillTop hazed as the far hills are at 0.62 of the height - the hills' old gradient top - to the
clear hillBottom at the frame's bottom - the lawn's old one; meadowAt gives the flowers' lawn color
on it. The foreground grass's roots keep hillBottom, the gradient's own bottom. The lawn at the
ground line now stands 0.42 of the way down that gradient where it was the clear hillTop, so it
moves by 0.01 to 0.20 (OKLab; Winter Night and Cyberpunk Night 0.20, High Noon and Underwater Realm
0.13-0.14), and the tufts on it, the theme's grass, with it - lost in Clear Day (0.08 -> 0.01),
Winter Night (0.20 -> 0.05), Underwater Realm (0.15 -> 0.06), Stormy and Calm Night (0.07 -> 0.02)
and Midnight Fantasy (0.08 -> 0.03); clearer in High Noon, Magic Forest and Lunar Eclipse. The
figures are measured again in step 4.

Then (Oj, 23:12, from four columns at 22:56) the mountains are hazed by height. The air thins with
height, so a point above the ground line takes the air beyond the trail along its line of sight:
from the eye at the ground line to a point dy frame heights up on a layer at D trail distances, the
integral from 1 to D of e^(-dy s / H) ds, which is (e^(-dy / H) - e^(-dy D / H)) / (dy / H) and the
distance less one at the ground line, so hazed() keeps its answer there. Shown with the mountains in
one neutral rock: by distance alone, and H 4, 2 and 1 frame heights; Oj took 4 (k_airScaleHeight).
In clear air the near range runs 0.57 to about 0.49 from foot to peaks and the far range 0.70 to
about 0.52; at H 2 and below the far range's peaks, being drawn taller, came out clearer than the
near range's. The ranges' hand-set 0.7 and 0.63 are gone; each range is a 13-stop gradient, every
stop its clear color at that height hazed at that height. The hills, their trees and the fireflies
stay hazed as at the ground line - their tops would only move from 0.25 to about 0.24.

Then (Oj, 23:58, from two defaults at 23:23) every theme's clear mountain colors are one neutral
rock in the theme's light: 8E8E8E and 616161 - the old rock's lightness without its blue - through
the generator's light rule, darker and tinted as the sky lights them, so night themes sit at its
floor, a dark gray. The other default shown took each theme's mountains from before the haze
experiment back out through the new haze; it ran out of range where those were lighter than today's
skyTop (Clear Day, Paper Sketch), brought Warm Orange Fall back rust against its painting, and sank
the night ranges into the sky. Clear Day's own picks and Warm Orange Fall's painted blue are
replaced with the rest; a theme's own pick comes after, against the haze as it now is. All 28
themes, the four unlisted ones too.

Then (Oj, 00:15) "reconsidering the layers distances together with 0.25 const - they sit too tight,
and their distances were chosen by judging the haze which was all wrong back then. So, spread them
out to give the mountains the vastness they deserve, judge the look - they all would washed out by
sky, so adjust the clear weather const, repeat until satisfaction". A layer's tile fitted to one
cycle's travel, p times 14388 units, so a slower range squeezed its ridges into spikes - the far
range at 0.07 already drew 1007 of the 2000 it asked for. The ranges now scroll by the camera's
whole journey over every cycle passed and repeat over their own period, today's drawn 1727 and 1007;
the hills and the clouds keep the per-cycle fit, which their speed affords.

Tuning it in mockups (Clear Day, then eight themes): with the ranges far, haze follows a point's
height on the screen more than its distance, and the far range, drawn taller, came out clearer than
the near one at the peaks whenever the air thinned quickly; the far range stays paler at every
height once the air thins over 16 frame heights or more. The haze curve a x / (a x + 1 - a) was the
old fit; the air's own law, 1 - (1 - a)^x for x stretches of the trail-to-hills air, opens the gap
between nearly clear hills and pale far mountains. Kept at 0.35, the hills (asked by Oj at 00:43
why) had kept a distance chosen under the wrong haze too, and went back with the rest. Of three sets
in motion Oj took H2 (00:53): the hills at 0.2 of the camera's speed, the near range at 0.05, the
far at 0.02, clear air 0.10 and the air thinning to 1/e every 24 frame heights. In clear air the
hills' top takes 0.10, the near range runs 0.39 to 0.36 from foot to peaks, the far range 0.72 to
0.55. The hills' tile now repeats every 959 units, 1259 before.

Then (Oj, 01:47) the tufts, the first of step 4's three passes: the tufts, which need no mountains,
then the mountains, then the figures. The tufts stand in two rows, 7 and 47 units below the ground
line, and each row is measured against the meadow's gradient where it stands. Nine themes stood
closer than 0.10 OKLab dE: Clear Day 0.01, Stormy and Calm Night 0.02, Midnight Fantasy 0.03, Winter
Night, Underwater Realm, Twilight and Paper Sketch about 0.06, Summer Sunset 0.08. Each was shown
lighter and darker, by the least change in L that reaches 0.10. The darker side carried the figures'
limit of 0.10 darker, which left Clear Day no darker option; Oj asked what kept it from the darkest
strip, and the limit was the figures' rule, not the tufts'. Oj took darker past it for Clear Day
(01:46), 0.125 down in L, 41773F to 1C531C, and then darker for the other eight, down in L by 0.02
for Summer Sunset, 0.04 Paper Sketch, 0.045 Twilight, 0.05 Underwater Realm, 0.06 Winter Night,
0.075 Midnight Fantasy and 0.095 Stormy and Calm Night, which reaches 001B10, near black. The
foreground's dark blades take the same change in L, so they keep their step below the grass.

Then (Oj, 01:57) "Tufts are not fixed in Cyberpunk night". Its tufts, 0091A3, stood 0.13 from the
lawn in OKLab dE, almost all of it hue - teal on blue - and only 0.05 and 0.02 in lightness. A tuft
is a few strokes two units wide, and at that size the eye reads lightness, so a hue difference does
not show it. Measured by lightness alone, Cyberpunk Night is the one theme far short; six of the
nine just darkened stand 0.09 to 0.10. Of darker (157583, L -0.085) and lighter (50C0D3, L +0.15) Oj
took darker (02:05): lightness 0.13 and 0.10 from the two rows, the foreground's dark blades 1E8184
to 076769 with it. The six were left as they are.

Then (Oj, 02:30 to 07:48) the mountains, step 4's second pass. By day the near range behind a
runner's head stood at L 0.52 to 0.65, inside the runners' band, and the haze kept it at 0.31 or
more even with black rock, so only lighter could clear them; at night it stood at 0.27 to 0.34,
below every runner but the black wolf. Two ways were shown: A, the whole rock lighter by day and
darker at night, and B, only the foot; Claude recommended B. Oj (06:44): "The highest tops do get
more sun light, so they are supposed to be lighter. There are no means in the code to achieve that
other than putting lighter precomputed values in the theme's tops. That's the main reason why there
are two fields in the first place." B defeats that, and the far range with darkened tops looks flat.
So A, moved only as far as brings the near range at a head to the lightness B reached. And the top
color stands for sunlight, which grows with absolute height: "the theme's top is the top of the
highest range and not of the each one, and a nearer range (which is not so tall) should take only
its own share of that color gradient". Each range had its gradient start at its own line, 0.25 and
0.38 of the frame's height; both now start at k_mountainTopShare, 0.25.

A then drew the near range's peaks paler than the far range's in Clear Day, High Noon and Magic
Forest. The shared gradient made the near peaks only about 0.01 darker, top and foot being 0.10 to
0.15 apart in L. The cause was the haze: it went toward skyTop, and there the rock was now lighter
than skyTop - Clear Day's 0.87 to 1.00 against 0.60 - so the haze darkened it, the far range most.
Oj (07:16): "the culprit here is the haze so the fix belong there. Taking the skytop was only a
guess which came out wrong. Moderately moving the haze anchor toward the skybottom will probably
give better result". Shown at 0.25, 0.5 and 0.75 of the way to skyBottom; the near peaks stop being
paler in every theme from 0.7. Oj (07:48): "Haze target should lay below 0.5 because haze are still
supposed to give some blue. I guess 0.33 is a good spot." That is k_hazeSkyBottomShare.

At 0.33 each theme's rock moves until the near range at a wolf's head takes B's lightness: lighter
by day (Clear Day +0.355, High Noon and Magic Forest +0.37), darker at night (Winter Night -0.22);
Toxic Waste and Lunar Eclipse keep theirs. Underwater Realm cannot get there, a lighter air raising
how dark its range can be, and goes as dark as the rock goes, -0.30. The near peaks still stand
paler than the far in Clear Day (0.81 against 0.79), High Noon (0.82, 0.80), Magic Forest (0.83,
0.81), Vintage Noir (0.55, 0.51) and five night themes by 0.01 to 0.02. Against the range 23 runner
groups stay short of 0.15 for the figures' pass, mostly hares from 0.109 to 0.149; Underwater
Realm's black wolf stands at 0.117. The four themes outside allThemes keep their mountains.

Then (Oj, 08:06) "We are still tuning mountains. Now the themes with issues will be hand tuned to
achieve more overall balanced look. Make the Clear Day mountains darker and bluer". Shown darker by
0.05 to 0.20 in L and bluer by 0.02 to 0.06 of chroma toward skyTop's hue; Claude picked L -0.15,
blue 0.06. Oj (08:25): "but the layers are indistinguishable?" Where the near ridge stands against
the far range both points are at one height, so with one gradient they share their clear color and
only the haze parts them - by as much as the rock differs from the air's color, Clear Day's 73A3BB
(L 0.69). Darker and bluer took the rock onto that color: the ranges stood 0.003 apart, 0.048
before. Turning the hue toward green at L -0.15 parted them only from a clearly green rock (hue 140,
chroma 0.08 for 0.031); Oj (08:44): "Not great. Let's stay on L -0.40 with blue 0.04" - 5F7583 at
the top, 384C59 at the foot, past the air on the dark side. The ranges stand 0.061 apart; our wolf
stands 0.03 from the near range behind his head and the hares 0.14 and 0.05, for the figures' pass.

Then (Oj, 08:47) "make the tops lighter": mountainTop shown lighter by 0.05 to 0.25, the foot kept.
Claude held +0.15 so the far peaks would stay off the sky; Oj (08:51): "Nothing is wrong with tops
disappearing into the sky". A lighter top brings the upper slopes nearer the air's color, so the
limit is the near range's tallest ridges against the far range behind them: 0.030 at +0.25, 0.024 at
+0.30. Clear Day's top is AAC2D1, +0.25.

Then (Oj, 09:03) "Still this one, which have turned from a Clear Day into a foggy morning. Make the
skytop brighter along with the mountains". Today's skyTop hue, 240, holds only 0.135 of chroma in
sRGB at its lightness, so the more vivid skies turned it to hue 250 or 255; Claude picked hue 250 at
L 0.65, 0B92F8, with the mountains 0.03 bluer, 98C5E2 / 254E67, and Oj agreed (09:21). Part of the
morning came from skyBottom, a warm cream the haze takes a third of; shown from warm to cool at its
lightness, Oj took cool 0.04 (09:29): C1E0F0. The ranges stand 0.043 apart at the near range's
tallest ridges; our wolf 0.08 from the near range behind his head, the hares 0.18 and 0.10. skyTop
and skyBottom are the theme's own, so Clear Day's Mill scene takes the new sky too.

Then (Oj, 09:36) "Increase the lawn flowers and foreground grass opacity". The flowers took half the
lawn's color and a front blade's root all of hillBottom; shown at 35 and 70 per cent, 20 and 40,
and none. The flowers answer at once; the blades hardly do, their own greens being near the lawn's
bottom - Clear Day's grass stands 0.04 off it in lightness even fully opaque, so a blade that is to
read needs a darker green, not more opacity. Oj (09:39): "B, for both; for all themes": the flowers
take a fifth of the lawn's color, a blade's root 0.4 of hillBottom.

Then (Oj, 09:39 to 10:41) Clear Day's figures. Every prop stood clear; our wolf stood 0.084 from the
near range behind his head (light 0.51 against 0.56), the hares 0.131 and 0.102, and the black wolf
only 0.09 below ours. Shown: A, our wolf 0.09 darker with the black wolf 0.12 darker still; B, our
wolf 0.31 lighter, a silver wolf. Oj (09:52) "The wolf's body is gradient?" - the body alone, light
along the back to shade at the flank - and (10:08) "what if ears and low jaw switch to dark, tail to
light, and only light make lighter": light 0.19 lighter, 91A1AF, puts his head 0.16 from the range
and the dark ears 0.29 (C). Oj (10:13) "May be draw the head and tail with gradient too?" A gradient
from a light above the backgrounds' lightness (0.53 to 0.57 behind him) to a shade below it crosses
that lightness somewhere, and there stands only by hue, about 0.07; on the head the stripe falls at
the eye. Oj (10:32): "I think the head can be made of one piece" - the head's oval and the snout as
one outline under one gradient, the snout still lifting about the hinge. Oj (10:41) took D2: head
and tail light to coat, top to bottom; ears and lower jaw dark. The sprite change is every wolf's in
every theme; the lighter light and the hares (brown 0.05 and gray 0.155 lighter, details only
rising) are Clear Day's.

Then (Oj, 10:54) "That wolf requires the other animals to match, at least the hare and hedgehog. BTW
the hedgehog's head is the same shape" - an oval and a snout, as the wolf's was. A first mock gave
the hare's and the hedgehog's heads a gradient only; Oj (11:02): "I see only the color difference.
by 'requires to match' I mean than now a 3D wolf is chasing a flat paper hare". So every part is lit
from above: the hare's body, haunch and hind foot, forelegs and ears darken downward, at most to her
shade a quarter of the way to black; her head and muzzle take one gradient, light to shade, and her
white tail grays toward its underside. The hedgehog's spines and back darken from the top of its
spines to the ground, and its face and snout take one gradient, each a quarter of the way to black
at the bottom. Shown soft (25 per cent) and strong (45); Oj (11:07) "Soft, soft". fillOval reads its
brush about the oval's own middle, so the hare's muzzle and the hedgehog's face are paths, filled in
the frame's coordinates like the head they join. In Clear Day the hare's darkest parts stand about
0.10 to 0.12 from the lawn and hills - her underside, below the light and shade the figures are
measured by.

Then (Oj, 11:23 to 11:37) Paper Sketch: "The animals read well and don't need changes. The stems and
toadstool look washed out. Make stems darker, toadstool a step more vivid. Remove the big flower
leaves own color and use the stem's (the last one for all themes)". Oj took A: the green and the
reed stems 0.08 darker in OKLab L (grass 49745B to 325D45, reedStem 69806C to 526955), the
toadstool's cap 0.03 more chroma at the same lightness (capLight AB776C to B96F60, capDark 7B5047 to
88483B). The foreground's dark blades move with the green to keep their step below it
(frontGrassDark 3F654A to 294F35), which mock A left where they were. In every theme the big daisy's
leaves take the green, and ChaseTheme.daisyLeaf is gone.

Then (Oj, 11:52) "High Noon is a strange theme with a glowing hills bottom that reads negative.
Let's try to reverse that". Its land ran from hillTop 4F7000 (L 0.50) at the hills to hillBottom
70CD71 (L 0.77) at the frame's bottom, lighter downward, as Magic Forest's and Lunar Eclipse's still
do. Shown: A, the two swapped; B, the lightnesses mirrored with each end's hue kept; C, one green
over a gentler range. Oj (11:58) "B it is, and darker grass": hillTop 9EC365, a sunlit yellow-green
at 0.77, over hillBottom 0E781B, a deep green at 0.50. The two are SceneTheme's, so the Mill's High
Noon turns with them. The runners stand as they did, the gray wolf's light 0.16 to 0.17 off the land
and the brown hare's 0.13 to 0.17.

The lawn's bottom then fell to 0.50, near the foreground blades' own 0.46, and they vanished. Shown
0.07, 0.13 and 0.19 darker, the dark blades keeping their step; Oj (12:31) took 0.13: grass 386516
to 1D3F00 (L 0.33), frontGrassDark 32591A to 153400 (L 0.29), the chroma clipped toward olive. The
lawn stands at 0.56 behind the tallest tips and 0.50 at the bottom, the tufts' rows at 0.63 and
0.59.

Then (Oj, 12:35) "Now to fix the mountains flip": High Noon's rock, F1F1F6 over C4C4C8 (L 0.96 and
0.82), is lighter than its air, 5FA4E5 (0.70). The far range takes about twice the near one's share
of the air, so it came out the darker one, the near range 0.04 to 0.05 lighter where they meet.
Shown three rocks darker than the air: A, Clear Day's slate blue; B, the sunlit top kept over a dark
gray foot; C, a warm stone. Oj (12:41) took B: mountainFoot 3A3A3D, mountainTop F1F1F6 kept. The
near range is now 0.04 to 0.07 the darker one. Where it shows behind the runners it stands at 0.52,
and the gray wolf stands 0.08 and 0.05 off it (light and shade), the gray hare 0.14 and 0.04, the
black wolf 0.10 and 0.19, the brown hare 0.18 and 0.12 - the figures' step to come.

Then (Oj, 12:48) "First rename these fields. The theme should not use color names for the fields."
ChaseTheme's coats are ourWolf, ourHare, theirWolf and theirHare, where they were grayWolf,
brownHare, blackWolf and grayHare - Oj's pick, matching ChaseScene's theirWolf and theirHare. The
ball's ballRed, ballBlue and ballYellow are ballPanel1 to ballPanel3, numbered as SceneTheme's
petals are, and ballWhite is ballBase, declared after the panels. The footnote's Winter Frost bullet
no longer needs to warn that brownHare holds a gray coat. Every theme renders the same bytes as
before at four times of the cycle, and undoing the renames gives back the old files exactly.
ChaseCoats::GrayWolf and ChaseCoats::BrownHare in ChaseScene are the icon's fixed coats, not theme
fields, and keep their names. The generator's keys follow the fields.

Then (Oj, 13:02) "mock the figures": against High Noon's dark near range ourWolf stood 0.07 and 0.06
off it (light and shade), ourHare 0.13 and 0.13, theirWolf 0.11 and 0.20, theirHare 0.13 and 0.04;
the props all stood clear. Shown at the meeting and with ourWolf running: A, each light alone
lighter, as in Clear Day; B, whole coats lighter, a silver wolf and pale hares; C, whole coats
darker. A and B darkened theirWolf's whole coat 0.045, C 0.17. Oj (13:13) took A: ourWolf.light
6E849C to 869CB5, ourHare.light AF8763 to CAA17C and theirHare.light 869398 to A0ADB2, each about
0.08 lighter, and theirWolf's light, shade, coat, far, dark and belly 0.045 darker (light 405063 to
344456). Every light now stands 0.15 off the range and theirWolf's shade 0.24. ourWolf's shade stays
0.06 off it and theirHare's 0.04, where the range is behind them; most of a shade sits low, against
the land. ourWolf's light is 0.30 above theirWolf's.

Then (Oj, 13:34) "Summer Sunset: mountains separation, washed out grass, the wolf's low contrast".
Its rock, C3BDBD over 95908F (L 0.80 and 0.66), stood close to its air, A4B4D4 (0.77), so the ranges
met only 0.02 to 0.03 apart. Shown A, gray with the foot darker; B, rock in the sunset's rose; C,
dusk violet. Its land, 497E55 over 3B6645, had chroma 0.086 and 0.072, about two thirds of Clear
Day's; shown 1.4 and 1.7 times as vivid, and 1.5 times and 15 degrees warmer (G3). Oj (13:38):
"Mountains: A; I like G3, but by grass I meant stems". mountainFoot 585453, mountainTop C3BDBD kept,
the ranges now 0.05 to 0.08 apart; hillTop 4D802B and hillBottom 3E6824, which the Mill's Summer
Sunset shares.

The stems are the one green - grass, with frontGrassDark and the reed stems. The old blue-green,
205331, turned teal-gray on the warmer lawn. Shown in G3's green, 235502, and 0.06 and 0.12 darker;
Oj (13:41) took 0.12: grass 113100 (L 0.28), frontGrassDark 0F2800, reedStem 30593A to 183800.

Against the new land and range, behind ourWolf at 0.52 to 0.60, his light (0.56) stood 0.04 off them
and his shade 0.15; ourHare's light 0.08. Shown A, his light alone lighter; A+, ourHare's light too;
C, his whole coat 0.125 darker and theirWolf 0.07 darker still. Oj (13:44) took A+: ourWolf.light
76747B to B0ADB5 (+0.19) and ourHare.light 946E4F to C39B7B (+0.15), both now 0.15 off; ourHare's
shade stays 0.13 off the lawn strip. The rake handle stands 0.09 off the trail, short of 0.10; it
stays as it is.

Then (Oj, 13:50) "Sahara heat: increase air thickness, make the stems darker". Every theme had the
default airHaze, 0.10; Sahara's air is a strong orange, FFA621. Thicker air pulls both ranges toward
it, so they part less where they meet: 0.04 to 0.05 at 0.10, 0.03 to 0.04 at 0.20, 0.02 at 0.30 and
0.01 at 0.45, where the far range nearly vanishes. Its stems, 6E804D at L 0.57, stood close to the
sand; shown 0.10, 0.17 and 0.24 darker, the dark blades and the reed stems moved with them. Oj
(13:53) took 0.20 and 0.17: airHaze 0.20, the first theme to state its own; grass 3F4F1D (L 0.40),
frontGrassDark 304113, reedStem 8A8051 to 594F21.

Then (Oj, 14:02) "the figures are fine, the next is Winter Frost: increase air thickness" - Sahara
Heat's runners and props, which the model put a little short, stay. Winter Frost's air is a pale
frosty blue, B0CBE9 (L 0.83), its rock a slightly warm gray, DBD7D7 over ABA6A6 (0.88 and 0.73). Its
ranges met 0.02 to 0.03 apart at 0.10 and 0.20, 0.01 to 0.02 at 0.30 and almost none at 0.45, where
they are one blue wall. Oj (14:05) took 0.30: the mountains take the frosty blue, and the two ranges
nearly merge.

Then (Oj, 14:08) "Make the frog icy" - Winter Frost's frog, a bright green, 679E07 over 30630F with
an olive belly. The snow behind him stands at L 0.87 to 0.91, so a pale ice frog at 0.86 stood only
0.04 off it. Shown A, ice blue; B, frosted mint; C, glacier blue - 0.11, 0.11 and 0.21 off the snow.
Oj (14:10) took A: frogLight 78C5D7, frogDark 307A9D, frogBelly E1F2F8.

Then (Oj, 14:12) "The leaf on the stump" - Winter Frost's, still summer green: leaf 4EA14C on a
shoot of stumpSprout 3E8936. The apple's leaf is the same field. Shown A, ice as the frog; B,
frosted mint; C, a withered brown leaf, which stands 0.30 off the snow where the icy ones stand
0.11. Oj (14:16) took C: leaf 97724D, stumpSprout 614731 - the apple's leaf is brown too.

Then (Oj, 14:18) "whiter hare" - Winter Frost's ourHare, a gray hare there (light 8B8B85, L 0.63).
Lifting the details with the fur, by the generator's rule, turned the inner ears and the nose white,
so the mocks lift the light, fur, shade and belly alone. Shown 0.12, 0.20 and 0.30 lighter, her
light 0.15, 0.07 and 0.04 off the snow. Oj (14:20) took 0.30: light EAEAE3, fur D6D6CF, shade
C2C2BB, belly E6FFFFFF, a cream-white winter hare whose underside, darkening toward the ground, and
warm white on the blue-white snow hold her together. The footnote's Winter Frost bullet says so.

Then (Oj, 14:22) "lighter their hare" - Winter Frost's theirHare, the brown one, light C38E5D (L
0.69). Her fur alone shown 0.07, 0.13 and 0.19 lighter; her warm color keeps her light 0.11 to 0.12
off the snow in all three, her shade 0.16, 0.12 and 0.11. Oj (14:23) took 0.13: light EEB785, fur
DDA978, shade CC976A, belly E6FFFFFE, a light winter tan.

Then (Oj, 14:25) "swap hares" - Winter Frost's couples had traded hares, ours gray and theirs brown,
since the generator's SWAP_HARES. They trade back: ourHare is the light tan, EEB785, and theirHare
the white winter hare, EAEAE3, all eleven fields exchanged (the details were the same in both).
SWAP_HARES is empty, well_lit.json holds the coats as they stand, and the footnote bullet about
Winter Frost's hares is gone, the theme no longer being an exception.

Then (Oj, 14:27) "level the wolf's and hare's depth": the wolf's body ran from his light to his
shade, the hare's from her light to a quarter of the way from her shade to black, so in Winter Frost
the wolves' bodies darkened 0.13 and 0.09 top to bottom and the hares' 0.24 and 0.28. Shown A, the
wolves to the hares' quarter; B, all at an eighth; C, the hares to their shade. Oj (14:33) took A:
drawWolf's body runs from the light to `unlit`, the shade a quarter of the way to black
(WolfSprite's k_unlitShare, as the hare's). Winter Frost's wolves now darken 0.21 and 0.14; Clear
Day's ourWolf, whose light alone was lifted, 0.38. Every wolf drawWolf draws takes it - the Chase's
in every theme, the icon's and Bot Talent's.

Then (Oj, 14:38) "Vintage Noire: remove color from the daze stars, thicken the air and if that
didn't flip the mountains darken them". Its sky runs from near black to mid gray, so its air is a
dark gray, 424242 (L 0.38), and its rock, 9E9E9E over 7D7D7D, lighter than it: the near range stood
0.07 lighter than the far one. Thicker air only shrinks that (0.015 at 0.45); the rock has to go
darker than the air. Shown A, air 0.20 and rock 383838 over 1B1B1B; B, air 0.20 and rock 292929 over
0D0D0D; C, air 0.30 with B's rock - the near range 0.03, 0.05 and 0.03 the darker one. Oj (14:44)
"C; a new field": airHaze 0.30, mountainTop 292929, mountainFoot 0D0D0D.

The daze stars were ChaseScene's constant DazeStar, FFD34D, in every theme. Shown: a new ChaseTheme
field, or the rubber duck's color, which is gray in Vintage Noir. Oj took the field:
ChaseTheme.dazeStar, after dust, FFFFD34D in every theme and C9C9C9 in Vintage Noir; ChaseColors
keeps DazeStarEdge, a gray. The footnote names the stars among ChaseTheme's colors and among the
yellow things. Vintage Noir's dark wolves now stand against near black mountains: ourWolf, light
3E3E3E, about 0.02 to 0.06 off the near range.

Then (Oj, 14:49) "Darker wolf and its tong, darker rake, darker apple, colored red on the toadstool
cap (the same color as the apple)". Shown a step and two steps darker, the cap in the apple's red in
both and theirWolf darkened with ourWolf to stay below him; Oj (14:52) "1 throughout except the red
- even darker", and of three reds past the second step took R1. ourWolf light / shade / coat / far /
dark 3E3E3E / 282828 / 343434 / 222222 / 161616 to 2F2F2F / 1A1A1A / 252525 / 141414 / 090909, his
tongue 606060 to 454545; theirWolf 202020 / 121212 / 191919 / 0C0C0C / 060606 to 171717 / 090909 /
101010 / 050505 / 020202; the rake 525252 / 3D3D3D / 454545 to 3D3D3D / 292929 / 303030; the apple
E24F41 / 9E2924 and the cap 515151 / 373737 to 980002 / 4E0002, the cap's spots kept light gray. The
wolves' lights stand 0.11 apart, a step under the 0.12 the scene keeps elsewhere.

Then (Oj, 14:56) "Red tongue". Shown both tongues in the apple's red 980002, both in its dark red
4E0002, and ours in the first with theirs in the second; Oj (14:59) took the first: ourWolf's tongue
454545 and theirWolf's 606060 to 980002, so the theme's one red is the apple, the toadstool's cap
and the wolves' tongues.

Then (Oj, 15:04) "Toxic waste: thicken air, green and flip the mountains". The sky 0A1E0A to 285028
makes the air 142E14 (L 0.27), and the olive rock 535142 / 383628 (0.43 / 0.33) above it left the
near range 0.02-0.03 lighter at the edge. Even black rock parts the ranges by about 0.04 at air 0.20
and 0.03 at 0.30. Shown A air 0.20 with a deep green rock in the sky's hue 052106 / 000700 (near
0.03 darker), B air 0.20 with a yellow-green 162800 / 020400 (0.03-0.04), C air 0.30 with A's rock
(0.02), D air 0.30 with B's (0.02-0.03); Oj (15:09) "C": `.airHaze = 0.30f` after `.hasStars =
false`, mountainTop 052106, mountainFoot 000700. The runners stand 0.21 or more off the near range.

Then (Oj, 15:13) "B with lighter tops": B's air 0.20 and foot 020400, with the top lifted. A lighter
top shows on the far peaks, which the thinning air hazes least, and merges the ranges where they
meet high, right of the middle. Shown top 203500 (near 0.03-0.04 darker), 294300 (0.02-0.03) and
345200 (0.01-0.03); Oj (15:15) took 294300: `.airHaze = 0.20f`, mountainTop 294300, mountainFoot
020400.

Then (Oj, 15:20) "Steampunk: grayer hills, rusty foliage, brighter toadstool and apples red", and
(15:22) "and thicker air". The rock 7D7774 / 55504D already sat below the air, so the ranges stand
0.05-0.06 apart at air 0.10 and 0.20, 0.035 at 0.30 and 0.01 at 0.45. Shown each on its own sheet:
air 0.20 / 0.30 / 0.45; the hills 7B4630 / 6B3B31 at 0.6, 0.35 and 0.15 of their color, lightness
and hue kept; the crowns rust brown, red rust and a lighter orange rust; the cap C06556 / 874134
three steps lighter and more vivid; the apples C86553 / 8E4133 as a tomato red, a crimson and a pure
red. Oj (15:28) "air 0.20, G2, R3, T2 and A1": `.airHaze = 0.20f` after `.isAfrica = false`, hillTop
64514A, hillBottom 574642, treeLeavesBase and treeCrown A35C18, crownMiddle and treeCrownMiddle
AB6019, crownLight and treeCrownLight B76920, capLight / capDark F66752 / B9412D, appleLight /
appleDark E6443D / A12623. The hills and treeLeavesBase are SceneTheme fields, so the Mill's
Steampunk land and trees turn with them. The toxic reds bullet in the footnote named Vintage Noir's
apples daylight's red, left over from before its deep red; it now says its apples, cap and tongues
share that red.

Then (Oj, 15:33) "take the leaf color for foliage": the crowns in chase.leaf's verdigris 458A77, the
stump's and the apples' leaf. Shown V1 the leaf as the crowns' base with the same steps up as
before, V2 the leaf as their middle tone, and the other reading, the leaves in the crowns' rust; Oj
(15:34) "yes, that one, less saturated" - V1 at 0.75, 0.55 and 0.35 of its chroma; Oj (15:35) "S2":
treeLeavesBase and treeCrown 618479, crownMiddle and treeCrownMiddle 668A7E, crownLight and
treeCrownLight 6E9488. The leaf itself stays 458A77, a little more colored than the crowns.

Then (Oj, 15:38) "Take the brown ground color for dust": the blown dust, effectColor1, a warm steam
white FFF2DC. Shown the brown the hills had, 7B4630, the ground now 64514A, and the trail 7D6D5D; Oj
(15:42) took 7B4630, its line comment "Rust brown (the blown dust)". Any brown draws the specks
darker than the gray sky, fainter than the white ones. effectColor1 is a SceneTheme field, so the
Mill's Steampunk dust turns brown too; chase.dust, the puffs where the wolf lands, stays CCC0AF.

Then (Oj, 15:44) "Magic Forest: the same treatment as High Noon". Its land ran 006D00 (L 0.46) at
the top to 50AD52 (0.67) at the bottom, and its rock FEF0FF / CEC1CF (0.97 / 0.83) above the violet
air 9E92F2 (0.71) left the near range 0.04-0.05 lighter at the edge. Shown the land with each end's
lightness swapped and hue kept, which with two near equal hues swaps the greens, with the stems as
they are, 0.07 and 0.13 darker; then on that land the top kept over a foot of 5E505F, 433543 or a
violet 3F3355. Oj (15:49) "B, M2": hillTop 53AD4E, hillBottom 006D12, the stems kept (0.34 against a
bottom of 0.46), mountainFoot 433543; the near range 0.03-0.07 the darker one. The land is
SceneTheme's, so the Mill's Magic Forest turns too. Line comments "Hilltops - light green (sunlit
canopy)" and "Lower parts of hills - dark green (dense forest)".

Then (Oj, 15:51) "Less saturated green", with the figures still to pick. Shown the land, the trees
and the stems together at 0.75, 0.55 and 0.40 of their color, lightness and hue kept, as Clear
Day's were; the trail, the leaves and the frog keep theirs. Oj (15:56) "G2": hillTop 76A372,
hillBottom 3B653A, treeLeavesBase 52824F, crownLight 5F945B, crownMiddle 568853, treeCrown 5E855E,
treeCrownLight 6C986C, treeCrownMiddle 638C62, grass 234121, frontGrassDark 1D361B, chase.reedStem
395C37. The Mill's lily pad, 32CD32, keeps its color.

Then the figures, measured again on the duller land: ourWolf's light 0.08 off, theirWolf's 0.12,
theirHare's 0.09, ourHare clear. Shown A each light alone lighter with theirWolf a step darker, B
whole coats lighter, C whole coats darker; Oj (16:01) "A": ourWolf.light 80809B to A3A3BF,
theirHare.light 8F8890 to ABA3AC, theirWolf light / shade / coat / far / dark / belly 4F4B60 /
373448 / 423F53 / 2F2A3D / 221D2E / E68C899F to 464256 / 2E2B3F / 393649 / 262134 / 1A1525 /
E6827F94. Every light stands 0.15 off; ourWolf's shade 0.07 and theirHare's 0.06 where the near
range is behind them, as in High Noon.

Then (Oj, 23:37) "his legs is whiter than body", and (23:47) "When you know the both body colors you
can get the exact match". Since 14:27 the body runs from the light to `unlit`, but the near legs
kept the flat `coat`, which sits between the light and the shade, so in every theme they stood 0.06
to 0.18 lighter than the body where they leave it (Underwater Realm 0.18, Twilight 0.16, Vintage
Noir 0.06). drawWolf now draws the near legs in the body's own gradient, `bodyGradient`, in the same
coordinates: where a leg crosses the body's edge the two are one color, and below the body's foot
the leg holds `unlit`. The far legs and every pad keep their steps from `coat` - `relit` scales
`far` and `dark` channel by channel by the ratio that takes `coat` to `unlit`. `coat` still draws
the head and tail underneath. Every wolf drawWolf draws takes it - the Chase's in every theme, the
icon's and Bot Talent's. Where `coat` stood far above `unlit`, as in Clear Day, Cherry Blossom
and Paper Sketch, the far legs and pads go near black.

Then (Oj, 17:54) "Underwater Realm: the wolf's too light, the mountains are too dark, the stems too
ethereal". The lighting pass had lifted ourWolf near white, light CFE1FE (L 0.90), 0.29 to 0.31 off
the teal hills and lawn behind him. Shown the whole coat 0.10, 0.15 and 0.20 darker; Oj (00:04) took
the 0.15 step "with even darker tips and red tongue". Shown the tips (`dark` - the ears, lower jaw
and tail tip) 0.10, 0.20 and 0.30 below that, and the tongue, near white FFFAFB, in daylight's
E97181, a clear red D33A3C and the theme's crimson FF1460. Oj (00:07) "R1", taken with the tips at
the middle step: light A0B1CC, shade 798AA7, coat 8C9FBC, far 6E7E9A, dark 26334B, belly E6CDCECE,
tongue E97181. His light stands 0.16 off the hills and the lawn.

Then the stems, teal on its teal land: grass 0F6E5F (L 0.48) on a lawn of L 0.58 to 0.60, the reed
stems 157E73 on hills near 0.63. Shown them 0.10 and 0.20 darker and in a kelp olive; Oj (00:12)
"Stems S2", 0.20 darker: grass 00322A, frontGrassDark 00261C, chase.reedStem 00403A, about 0.30
below the lawn.

Then the mountains. Oj (00:12): "mountains should come with air thickening - and as it is water the
thickness is match greater that the normal air". Shown .airHaze 0.30, 0.50 and 0.70 over the rock as
it was: the near range from L 0.19 to 0.29, 0.33 and 0.34, the far one to 0.33 and on, the two
merging into one silhouette past about 0.4. Oj (00:16) "Between A1 and A2 with lighter tops": at
0.40 the near range, 20 trail-distances away, is about 90 percent water from foot to peak, and the
air thins with height over 24 frame heights, so even a top of L 0.66 lifted the peaks 0.02. Oj
(00:18) "If that's so back to 0.3": .airHaze 0.30, the ranges 0.29 and 0.33, 0.05 apart. At 0.30 a
lighter rock top still shows little - L 0.79 lifts the near peaks 0.05.

Then (Oj, 00:25) "leave the tops as they are, slightly enlight the top water", and (00:28) "U2":
skyTop 000080 to 03279A, 0.08 lighter, its hue and color kept. The water's haze is two parts skyTop
to one of skyBottom, so the ranges lighten with it, to 0.35 and 0.39, 0.05 apart. The Mill's sky is
the same field and lightens too.

Then (Oj, 00:33) "Lunar Eclipse: darker wolf's legs, daze stars matching the sky ones". Its sky
stars are drawn in its sunDisk, the eclipsed moon's light pink FF99CC, so its dazeStar is FF99CC in
place of the yellow FFD34D; the gray outline stays, and parts them from the dark hills.

Its legs: since the near legs take the body's own gradient, they go darker only with the body's
underside. Shown the flank 0.08 and 0.15 darker (this theme), and the legs darkening on past the
body's foot to the paws (every wolf); Oj (00:40) "A1 with purpleish coat" - the flank 0.08 darker,
and the fur, a faint blue-violet (hue 284, chroma 0.04), turned to the theme's purple, hue 304 like
its horizon, moon rim and glow, at its own lightness. Oj (00:42) "P2", chroma 0.075: light B7A1D4,
shade 786493, coat A58FC1, far 84709F, dark 705C8A, belly E6EADCFF. The legs end at L 0.44 where
they were 0.50. theirWolf stays gray.

Then (Oj, 00:45) "Move the hare to the purple-ish zone": ourHare's brown (hue about 50) turned to
the purple range at its own lightness and color, light, fur, shade and belly; its ear inside, nose,
tail and whiskers kept. Shown hue 304 (the wolf's), 325 and 345; Oj (00:47) "H3", the plum-rose
furthest from the wolf: light C185A7, fur B27898, shade A06888, belly E6ECD3E0. theirHare stays
gray.

Then (Oj, 00:56) "Put those characters into Twilight": Twilight's ourWolf and ourHare take Lunar
Eclipse's whole coats, the purple wolf and the plum-rose hare, every field. On Twilight's blue-gray
land his light stands 0.22 to 0.25 off what is behind him and hers 0.18 to 0.21; his flank is 0.07
from the lawn by lightness and parts from it by hue.

Then (Oj, 01:25) "Darker the wolf's tips, purple hint to the ball and the frog": shown the tips
(dark) 0.10, 0.20 and 0.30 darker, and the ball's and frog's colors moved 0.20, 0.35 and 0.50 of
the way toward the theme's purple (chroma 0.12 at hue 304) at their own lightness. Oj (01:27, 01:28)
"2", "1" - the tips at the second step, the hint at the first: dark 39264F; ballPanel1 D85669,
ballPanel2 5876D9, ballPanel3 F8D085, ballBase FCEDFF; frogLight 76975A, frogDark 415D3F, frogBelly
C2BDAE. Lunar Eclipse keeps its tips at 705C8A.

Then (Oj, 01:30) "darker stems, lighter trunks": shown the stems (grass, frontGrassDark,
chase.reedStem) 0.08, 0.15 and 0.22 darker and the bark and its groove 0.10, 0.20 and 0.30 lighter,
hue kept. Oj (01:35) "1": grass 143438, frontGrassDark 0E2B29, chase.reedStem 2D3F49; bark 6C5761,
barkShade 473940. The bark is shared, so the stumps, the branch run's tree, the far hills' trunks,
the signpost's post and the apples' stems lighten with it, and in the Mill its pines and sail
frames.

Then (Oj, 01:43) "the far paws are far too darker", after asking where the paws and far legs come
from: the far paws were `dark`, the tips' color, re-lit, so Twilight's darker tips took them near
black. Oj (01:48) "take the tip color for the near paw. for the far leg and paw take a step below of
the corresponding near leg colors": a near paw is `dark` itself; a far leg is the body's gradient
and a far paw is `dark`, each scaled by the step that takes `coat` to `far` (relit), the theme's own
step from a near leg to a far one. `far` is drawn nowhere itself; with `coat` it sets that step.
Every wolf drawWolf draws takes it. Where a theme's tips are lighter than its legs, as in Lunar
Eclipse (705C8A over legs at 5A4B6E), the near paws are lighter than the legs.

Then (Oj, 02:06) "make the magic forest hare much much lighter": its ourHare, the pink one, lifted
0.12, 0.20 and 0.28 in light, fur and shade at its own hue and chroma, the belly as far as L 0.97.
Oj (02:08) "L2", 0.20 lighter: light FFC9DC, fur FFB1CF, shade EE9FBC, belly E6FFF1F6. Her light
stands 0.29 to 0.32 off the green behind her, where it was 0.17 to 0.19; her ear inside (F2A2AC) and
nose now sit darker than her fur.

Then (Oj, 02:24) "In toxic waste make the wolf greener, his tips a bit darker, hare much lighter":
shown his fur toward the theme's lime (hue 137) at chroma 0.04, 0.07 and 0.10 at its own lightness,
his tips 0.05, 0.10 and 0.15 darker, and the hare 0.12, 0.20 and 0.28 lighter in her brown. Oj
(02:28) "The wolf 2, the hare 3 - fix its tail and add a green hint": the wolf light 89A87D, shade
708E64, coat 7E9C72, far 68865D, dark 405C35, belly E6B7C6B0. The hare's tail, a gray A6A493 darker
than her new fur, went to a near-white cream, and her fur, belly and tail were moved part of the way
toward the green; Oj (02:29) "G2", a quarter of the way: light C7BE8B, fur BCB482, shade B1A877,
belly E6E9EEC2, tail ECF7DA.

Then (Oj, 02:31) "Steampunk: darker hedgehog coat": its spines, a light steel gray 6E6E76 over
8C8C96, shown 0.08, 0.15 and 0.22 darker at their own hue; the face and ears kept. Oj (02:34) "H2":
spinesDark 44444C, spinesLight 60606A. On the trail (7D6D5D) the dark spines stand 0.16 off and the
light ones 0.07, where they were 0.04 and 0.11.

Then (Oj, 02:37) "Twilight: much much lighter hare": its plum-rose hare shown 0.12, 0.20 and 0.28
lighter at its own hue and chroma. Oj (02:38) "The latest, and to Magic Forest too": both hares at
the third step, 0.28 above where each started - Twilight light FFEFF7, fur FFD9ED, shade FCBEE0,
belly E6FFF0F8; Magic Forest light FFF0F5, fur FFDAE7, shade FFBED6, belly E6FFF1F6 (its 02:08 step
was 0.20). Near white with a blush of their pink, they stand 0.44 to 0.46 off Twilight's land; their
belly patches all but merge with their bodies. Oj (02:42) "Take to twilight L2 hare, keep the magic
forest's L3": Twilight's hare at the second step instead, light FFC6E6, fur F4B6D7, shade E1A4C6,
belly E6FFF0F8, 0.37 to 0.39 off its land.

Then (Oj, 02:45) "Take the midnight reeds stems from the other stems": Midnight's chase.reedStem, a
near-black 031504 that vanished into its dark hills, takes its grass, 2C422B, the color of its
tufts and daisy stems. The Mill's reed stem, SceneTheme.reedStem, keeps its own.

Then (Oj, 04:16, on a Clear Day screenshot) "Don't like this elephant shaped hill": the near
range's flat-topped hump, a smaller bump beside it and the long slope after them - a back, a head
and a trunk. It is one stretch of the ridge and comes back about every two and a half cycles. Shown
A its phase shift 3.5, B and C its ridges narrowed to a 1150 period with shifts 3.5 and 0.6. Oj
(04:29) "A": k_nearRange.phaseShift 2.3 -> 3.5; the hump is one summit now, its width kept.

Then (Oj, 04:35, on a Clear Day screenshot) "Make flatter": our wolf's body ran 0.38 from light
to unlit, where most themes' wolves and the hares run about 0.21 - the 10:08 lift had taken light
alone 0.19 up. Shown, each to 0.21: A light kept and the rest lifted, a pale wolf; B both ends to
the middle; C the rest kept and light lowered. Oj (04:45) "C": light 91A1AF -> 5F6D7B. Measured
against the frame without him over 15 moments, his back stands as far off the land as before
(median 0.14) and his legs keep their 0.28; his light now stands only 0.10 above the black wolf's.
High Noon, Summer Sunset and Magic Forest, their light lifted the same way, still run 0.29 to 0.39.

Then (Oj, 04:49) "High Noon and Summer Sunset the same". Summer Sunset: light B0ADB5 -> 79777E,
his body 0.39 deep -> 0.21; his back off the land falls from a median 0.16 to 0.13 over 15 moments
(least 0.09 -> 0.07, against the gray range). High Noon held: there the same step takes his back
to 0.03-0.04 off its slate near range at three of the 15 moments, which is what its light was lifted
for.

Then (Oj, 04:57) "keep light and tips, lift rest" for High Noon: shade 4B5F75 -> 687D94, coat
5D738A -> 7B91A9, far 415569 -> 5D7287 and belly E6A4B8CD -> E6C4D9EE, each 0.10 up in L, chroma and
hue kept; light 869CB5 and the tips 304256 stay. His body 0.29 deep -> 0.21; his back off the land a
median 0.155, least 0.059 (was 0.164, 0.063), his legs 0.28 at the median, least 0.14. And "rename
dark to tips": WolfCoat::dark is WolfCoat::tips - ears, lower jaw, the tail's tip and the near
paws - in the sprite, WolfCoats::Gray and every theme.

Then (Oj, 05:02) "The same in Magic Forest", as High Noon: shade 5C5C75 -> 8787A2, coat 6E7089 ->
9B9DB7, far 525269 -> 7D7D96, belly E6B6B4CC -> E6E6E4FD, each 0.15 up in L; light A3A3BF and the
tips 403F55 stay. His body 0.33 deep -> 0.21; his back off the land a median 0.139, least 0.098 (was
0.125, 0.086), his legs 0.17, least 0.13 (was 0.22, 0.16). Lowering his light instead would have
taken his back to 0.04 off the violet range.

Then (Oj, 05:11) "Darker the wolf's tips" in the five night themes and Neon City Night. Their
tips sat level with the body's foot. Shown 0.10, 0.20 and 0.30 darker; the ears stand against a dark
range or sky, so a darker tip crosses it and the ears vanish on the way (0.03-0.09 at 0.10 and
0.20). Oj (05:19) "Keep the tips, mock the paws a step darker": the paws leave the tips and take
their own color - a near paw the coat-to-far step below the tips, a far paw that step below a near
one. The step is 0.03-0.075 in L; most themes' paws now stand 0.08-0.09 below the leg's foot,
Midnight Fantasy's 0.03 and Lunar Eclipse's level with it. Oj (05:23) "That works, make a rule".
Every wolf drawWolf draws.

Then (Oj, 2026-11-14 08:59) "when the camera accelerates the wind in the hills blowing the opposite
way slows down while it should be speeding up". The dust was drawn with the rest of the weather in
the far hills' tiles. Measured over the speed-up after a trip, it went from 96 to 162 units a second
on screen - its own 96 and the hills' 0.2 of the camera's 330 - while the trail under it went from 0
to 330, so against the ground it slowed, stood and then drifted back. Oj (09:41) "It's a perception
playing tricks with me. Because the foreground moves very fast, the dust on the background seems
frozen despite actually moving faster."

Then (09:42) "Let's try to distribute the dust particles between layers". Shown: four layers at
0.2, 0.4, 0.7 and 1.0 of the camera's speed with one wind for all, at today's wind (the far layer as
before) and at a third less. Oj (09:50) "A; every layer effect should be over that layer", and
(09:57) "Over the runners, down to the layer's bottom - which for the runners is the scene's bottom,
not their feet"; the trail's layer behind the runners was the other place shown. Then (10:06) "And
the same split to the rain and snow effects. The fireflies stay on the hills and the lightning stays
on the most distant layer", and the leaves and petals too. Shown: every layer falling at today's
speed on screen, or one speed of falling for all with nearer layers falling faster; Oj (10:13) "A",
the latter.

The effects gained a pace and a seed, and Weather a density, a pace for falling, one for the wind
and a seed, which drawWeather hands on; the mill draws the defaults and is the same to the byte, as
is every Chase theme without weather. A pace is rounded piece by piece to whole loops a cycle, so
the trail layer's rain falls 16, 20 or 23 frame heights a cycle against the hills' 4, 5 or 6. The
trail's layer brings a share of the weather back over the runners, where all of it fell before
"move other effects onto the hills layer".

Then (Oj, 2026-11-15 13:11) "Reduce the dust particle length 2 times, increase count 2 times", for
both scenes. A BlowingDust streak runs 5 units back and 1 down, where it ran 10 and 2, and a set
holds 100 streaks, where it held 50, so each layer's share of them doubles too. Sahara Heat, Vintage
Noir and Steampunk blow dust in both scenes; Desert Dusk sets hasDust too and is left out of
allThemes.

Then (Oj, 13:17) "one more round - repeat the same": a streak runs 2.5 units back and 0.5 down, and
a set holds 200. Stroked a unit wide with round caps, a streak is a short dash now. At 1920 by 1080
on the CPU backend a Sahara Heat frame takes about 0.5 ms more in the Mill and 0.2 ms more in the
Chase, near the noise of the measurement.

Then (Oj, 13:22) "Make Vintage dust dark, and Sahara's brown", and from sheets of three shades each,
"B - dark brown" and "A - black". The dust takes its color from the theme's effectColor1, which
neither theme draws anything else with: Sahara Heat's is 6B4226, where it was white, and Vintage
Noir's 44000000, where it was 44FFFFFF. The alpha byte does not reach the dust - withOpacity
replaces it with the scene's dust opacity - so Vintage Noir's 44 is kept as it was.

Then (Oj, 13:28) "Sahara: brown": Sahara Heat's effectColor1 is 8B5A2B, the sheet's A.

Then (Oj, 13:33) "rain droplets: 4 times shorter, 4 times count", in both scenes as with the dust. A
drop runs 6.25 units, where it ran 25, still stroked 1.5 units wide, and a set holds 400 drops,
where it held 100, so each layer's share of them is four times as many. Stormy Night and Toxic Waste
rain. At 1920 by 1080 on the CPU backend a Stormy Night frame takes about 0.5 ms more in the Mill
and 0.2 ms more in the Chase, near the noise of the measurement.

Then (Oj, 13:37) "Make 2 times longer, keep the count": a drop runs 12.5 units, 400 a set.

Then (Oj, 13:44) "Make the birds dark dark green", of Toxic Waste's flock, and (13:45) "They must
have their own color". The flock drew in the Chase's crowBody; SceneTheme has a flock color of its
own after windowLight, the 41st, so colorsNum() is 41 + ChaseTheme::colorsNum(). Every theme sets
it, to its crowBody but Toxic Waste, whose flock is 071505, the darkest of three greens shown. The
other 23 themes draw the same to the byte in both scenes; a crossfade blends flock with the rest.

Then (Oj, 13:54) "on vintage noire make the mommy duck dark, the fish dark, the water jet visible",
and from a sheet of three each, "The fish: A; the water: B (and the fix the sprinkles too); mama
duck: B with the light wing and the white eye". Asked how to wire them: "make foam much lighter -
it's lacking contrast too, for the others make fields"; then (14:05) "the wheel is also invisible".
The mother duck wore the Chase's birdBody and birdWing with the cowDetail eye; the fish was
stoneLight a step of 0.3 in Okhsl lightness off the water's, darker over light water and lighter
over dark (k_fishContrast); the trough poured riverTop 0.45 of the way to foam. SceneTheme has
motherDuckBody, motherDuckWing, motherDuckEye, fish and troughWater after flock, 42 to 46, so
colorsNum() is 46 + ChaseTheme::colorsNum(), and every theme states what it drew before, worked out
by the old rules; the rule and k_fishContrast are gone. Vintage Noir's duck is 161616 with an A7A7A7
wing, the ducklings' shade, and a white eye; its fish 1A1A1A; its trough water white; its foam
C8FFFFFF, where it was 96B4B4B4, which whitens the drops, the steam, the foam at the wheel's foot,
the rings and the wakes; its millWheel 404040, where it was 747474. The other 23 themes draw the
same to the byte in both scenes, and Vintage Noir's Chase too.

Then (Oj, 14:18) "Make the roof darker, the timber lighter", of Vintage Noir, and from a sheet of
three each, "the timber slightly darker, less than A; the roof: B". The roof is 4A4A4A over 2C2C2C,
where it was 7E7E7E over 555555. The mill's timber was the Chase's bough, which also draws the
footbridge and the signpost's frame and writing; in Vintage Noir the writing on its 535353 board
would have gone at 505050. SceneTheme has millTimber after troughWater, the 47th, so colorsNum() is
47 + ChaseTheme::colorsNum(); every theme sets it to its bough, Vintage Noir to 505050, a step
darker than the sheet's A. The footbridge and the signpost keep bough. The other 23 themes draw the
same to the byte in both scenes.

Then (Oj, 14:26) "so, the dust opacity field is redundant because it replaces the color's alpha?" -
the other way round: withOpacity replaced the color's alpha with the effect's opacity, so the
theme's alpha was dropped. Five themes carried one that did nothing: Stormy Night's rain 78, Toxic
Waste's B4, Winter Frost's and Winter Night's snow DC, Vintage Noir's dust 44. Oj (14:29) picked
making the alpha count: the dust, the rain, the snow, the leaves and petals and the fireflies' light
are drawn with faded(color, opacity), the color's alpha times the opacity, as the fireflies' glow
already was, and those five effectColor1 alphas are FF, so nothing fades. faded rounds where
withOpacity cut, so in the frames checked the ten themes with rain, snow, leaves, petals or dust
moved by at most 2 levels in a byte; the rest, the fireflies' themes among them, are the same to the
byte.

Then (Oj, 14:34) "Darker the vintage timber": Vintage Noir's millTimber is 303030, the darkest of
three shown, where it was 505050.

Then (Oj, 14:43, a Golden Hour screenshot) "Make the sprouts darker". Shown: the meadow's tufts at
0.85, 0.7 and 0.55 of their Okhsl lightness; Oj "show the whole scene", then "I don't see the
sprouts on the near bank getting darker" - the near bank's blades, grass and frontGrassDark, went
with them in the next sheet - and "A". As with High Noon's sprouts, the step is in the theme: Golden
Hour's grass is 4F782F, frontGrassDark 446A2D, bladeMiddle 4A881E and bladeDark 3C7212, each at 0.85
of its lightness (5F8E3A, 527E37, 58A224, 488717 before). The tuft the cow grazes and the Chase's
grass darken with them.

Then (Oj, 15:00) "Is the mill and the bridge on the same layer?" - no: the bridge stands at 0.652 of
the frame's height, in the field, drawn before the field's weather, and the mill at 0.80, after it;
and the bridge was drawn in its clear bough while the trees and tufts beside it are hazed. Oj
(15:02) "haze it to match": drawBridge takes its wood, its shade and its rail's light through hazed
at the parallax of its foot's row, as drawFir and drawBroadleaf do, and its mirror in the pond with
it.

Then (Oj, 2026-11-16 01:09), having asked what the chimney, the foundation and the bridge are drawn
with and whether millTimber is worn outside the mill: "Move millXXX fields used for the mill body
and attached parts into the new struct. Finish moving themes into their files". Asked about
windowLight and troughWater, worn by nothing but the mill as well, he picked moving them too.
MillTheme holds bodyTop, bodyBottom, roofTop, roofBottom, timber, windowLight, wingFabric, wheel and
troughWater, in TimberMillColors' order, and SceneTheme carries it as `mill`, just before `chase`,
so the colors still stand in one row from skyTop to the end of `chase`: colorsNum() is 38 +
MillTheme::colorsNum() + ChaseTheme::colorsNum(), 172 as before. The plinth, the chimney and the
door stay on the Chase's stone and bark, and the footbridge on bough, which the Chase draws too.

Oj had moved Clear Day and High Noon into partitions of ClaFi.PathArt.Themes, one file each under
Themes/, PathArt.Themes.<Name>.cppm, and given Clear Day new mill colors on the way. The other 26
followed, among them the four allThemes leaves out - Pastel Dream, Neon Jungle, Desert Dusk and
Retro 80s - as every interface partition has to be exported by the primary interface.
PathArt.Themes.cppm keeps the export imports, in allThemes' order with those four after them, then
allThemes and getTheme. In every theme the mill's colors moved into a `.mill` block before
`.chase`, each line keeping its comment; the blank lines Oj had put around them in Clear Day and
High Noon went with them, and High Noon's file lost a line of four spaces after the namespace's
brace. In the shared items the 28 files stand together after PathArt\Sprites, Clear Day's and High
Noon's moved there from where Visual Studio had put them, and the filters have a PathArt\Themes
folder.

A dump of every color of all 28 themes by name, with the span from asArray() to colorsEnd(), came
out the same before and after, and the Mill, the Chase and the Comet the same to the byte in the 24
listed themes.

Then (Oj, 2026-11-16 18:14) "why is chase dust much less visible?", and (18:15) "especially the
black one here", of Vintage Noir's two-tone dust. Against the mill, both at 1920 by 988: the Chase's
Vintage Noir sky is 434343 to 484848 where the mill's is 616161 to 696969, under dust of 303030;
0.68 of its streaks went to the layers at 0.2 and 0.4, drawn at 0.6 and 0.7 of the size, 9 pixels
a streak against the mill's 14; and three of its four layers stop at the ground line. It draws the
dust stronger than the mill, 0.6 to 0.85 against 0.3 to 0.5. Then (18:26) "but there's a layer
closer to the camera in the Chase with the tall grass": the front grass, at 1.35 of the camera's
speed, held no weather. A fifth layer over it, adding 0.12 or 0.25, was shown; then (18:29) "Move
the most far one to front, it's not visible anyway", shown with the far layer's 0.4 moved as it is
or cut to 0.25, and over the rain, snow, leaves and petals, and Oj (18:33) "moves as it is, all the
weather". k_weatherLayers runs 0.4, 0.7, 1.0 and 1.35, holding 0.28, 0.2, 0.12 and 0.4, and the
front grass's layer, k_frontWeatherLayer, is drawn after drawFrontGrass, down to the frame's
bottom. Size and strength run on past the trail by the same lerps, to 1.18 and 0.96 there. Each
layer's seed is its index's, so the three that stayed draw their weather in new places.

Then (18:36) "why the layers shares are not equal?", and (18:37) "to keep the density equal. That
must stay". A share times the square of its layer's size stood at 0.144, 0.137, 0.145 and 0.12 from
the far hills to the trail, and the far layer's 0.4 moved to the front grass made the front's 0.55.
Shown: the front at 0.1 with the other three kept, 0.7 of the weather, or all four re-spread at one
density over the whole count; Oj (18:42) "B". The layers hold 0.4, 0.27, 0.19 and 0.14, each near
0.194 in share times size squared, 1.4 times as dense as the layers stood before.

Then (Oj, 19:37) "On Lunar Eclipse, Twilight, Magic Forest make the hare more brown": the three
themes whose hare ran pink. Each takes the daylight family's brown, at the lightness its own
background asks for. Lunar Eclipse takes Midnight's honey brown, light C48D61, fur B48055, shade
A36F47, belly E6E2D3B8; Twilight a fawn a step lighter for its lighter land, E3B78E, CFA175, B98A5D,
belly E6F7E8D4; Magic Forest a light fawn for its sunlit green, E6C49B, D2AD7D, BC9663, belly
E6F8E9D2. Her ear inside, nose, tail, whiskers, mouth and teeth keep their colors, and the other
couple's gray hare stays gray. On the frames drawn at 1600 by 900 her light stands 0.30, 0.32 and
0.26 off the meadow behind her, where it stood 0.31, 0.38 and 0.38; her shade nearest the trail is
0.158, 0.063 and 0.074 against it, as Clear Day's 0.088 is.

## MillScene

**Land and water redrawn** (Oj, 2026-11-14: "The Mill scene now is the most boring and cheap"). An
animated mockup, "Mill Rework", showed depth, a winding river with reflections, a redrawn mill, a
near bank and a two-cycle story, each on a switch. Oj: "I like", then picked the mockup's peaks
over the Chase's wave ridges, a new theme field for the windows' night light, the gator surfacing
in the pond, and building it step by step: land and water, reflections, the mill, the trees and
figures, the life. This is step 1.

- hazed went from ChaseScene's anonymous namespace to ClaFi.PathArt.Air, with
  k_hazeReferenceParallax for the Chase's k_hillParallax as the reference. The Chase's frames came
  out the same to the bit in Clear Day, Warm Orange Fall and Steampunk at four moments each.
- The valley floor's parallax runs (y - 0.542 h) / (0.80 h - 0.542 h), so the far hills' foot at
  0.56 h stands at 0.07. The mockup hazed the far hills at 0.36 and the floor's far edge at 0.32 in
  clear air; through hazed they take about 0.29.
- The old single bitmap became two, m_sky and m_land, so the stars, the sun's rays and the clouds
  fall behind the mountains. Both are drawn through a private CPU canvas, which lets the land use
  the kit's SceneFrame helpers; the raster clip is held across it as before.
- ReedsSprite at the near bank's size swung like poles - it turns each reed about its foot by
  0.08 of a turn - so the bank's cattails are the scene's own, as the mockup drew them. The Chase's
  reeds are unchanged.
- Still from before, moved to the mockup's places until their steps: the sun, the orbiting clouds,
  the mill house, sails and wheel, the cow, the firs, the peeking wolf and gator, the lily.
- 7.5 ms a frame at 1920 x 1080 in the container's clang build (the Chase 7 ms there), 48 ms for a
  frame that draws both bitmaps again - every frame of a theme crossfade.

Then (Oj, 12:42) "I think this piece of land is not supposed to block the river": a low rise drawn
over the river's far end to hide its source read as a strip of land lying across it, its one flat
color off the floor's hazed rows and the river's tip showing beyond it. The rise is gone, and the
river starts as a point at the far hills' foot.

Then (Oj, 12:50) "The predator with his tree should be further away in the field, where he can
actually watch the cow. In the current position he can't because the mill's blocking his view."
Shown A in the field right of the cow, B by the river bend, C across the river at the woods' edge;
Oj (12:58) marked his own spot on the mockup instead, up the field on the right. His fir moved from
0.865 / 0.80 to 0.884 / 0.636, where the mill stands nearer than the line between him and the cow,
and the far predator and his fir are drawn before the cow. Then (13:00-13:01) "Closer", "On the
line with the cow": the fir's foot takes the cow's row, k_cowFootShare.y, at 0.884 across the field.
Then (13:04) "just a bit further": 0.018 of the frame's height behind her row.

**Reflections** (step 2, Oj 13:14 "The next step"). WaterReflection, a kit class beside
SceneLayer. CpuBackend::drawPixelViews clips a view to rectangles only, and Direct2D uploads a view
into its shared bitmap, so the water's shape cannot come from a path clip on the composite: the
reflection is cut to the water's coverage in its own row pass, with each row's first and last
covered column kept so the pass skips the land. The pass reads the mirrored band, shifts the row,
scales the four premultiplied channels by opacity x shading x coverage, and the band goes in with
one drawBitmap. The mirror canvas is kept and reused; it is the third HeldRasterClip copy (with
SceneLayer's and ShadowPainter's).

- Kept: the mountains and far hills about the horizon, the bridge about its deck, the three firs
  by the shore about their feet, the house about its foot and clipped below it. Every frame: the
  wheel and the sails, clipped the same way. The mirrored sails' hub falls below the frame at
  16:9, so only the lower tips show.
- The ripples are the mockup's waves in units of the frame - two sines of the row, 13 and 21 turns
  a cycle, a 0.4 to 4 unit reach - and its banded shading, 9 turns, at 0.42.
- The bridge left the land bitmap: kept there, the reflection drew over its deck.
- At 1920 x 1080 in the container: 9.5 to 13 ms a frame (7.5 before), and 76 ms for a frame that
  keeps the layers and the reflection again (48 before).

Then (Oj, 13:32) "This fir is pointless": the fir on the right knoll stood behind the mill, and
only its tip showed, a sliver beside the roof. It is gone and the right knoll is bare. The still
firs are two lists, k_knollFirs behind the broadleaf trees and k_shoreFirs, which the pond mirrors.

**The mill** (step 3, Oj 13:36 "step 3 is the mill itself"). MillSprite redrawn as the mockup drew
it, in the mockup's units: a timber framed house on a stone plinth with its right side in view, a
planked roof plane, a chimney and barge boards; a bucket wheel; a trough pouring onto the wheel's
left side, drops, spray and foam; the chimney's smoke; lattice wings. Five functions, drawn in that
order: drawMillSmoke, drawMillHouse, drawMillWheel, drawMillWater, drawMillWings.

- MillPose gains wheelTurns and cycleTime; size is pixels per unit of a mill whose front wall is
  112 units wide, the mockup's. The hub stands at 126.
- MillColors holds 20 colors, which millColorsOf takes from the theme: the Chase's bough for the
  timber, bark and barkShade for the door, the stones for the plinth and chimney, sunDisk for the
  sunlit wall and spokes, skyBottom 0.45 toward black for unlit glass, windowLight for the lamp,
  riverTop and foam mixed for the poured water, cloud toward skyBottom for the smoke.
- The wings' wood is bough, as in the mockup, where it was bark. Lunar Eclipse's bark is the teal
  of its wheel (Oj, 05:38, "the Mill's pines and its wing frames"), so its wing frames turn brown.
- WaterWheelSprite redrawn the same way: two rims, eight spokes, eighteen buckets, a far rim
  behind, and its own WaterWheelColors. The mill places it, so the scene does not know where the
  wheel stands.
- The sprite draws no upside-down copy of the house any more, so the scene's clip at the water line
  is gone, and so is MillScene::drawWaterFoam. The ground shadow under the house is the scene's.
- The mockup's rates in seconds became whole counts a cycle near them: the smoke rises 4 times and
  sways 6, drops fall 64, spray leaps 36, foam bobs 57 and swells 45.
- The eaves' shadow is the Chase's shadow at 1.4 of its alpha, held to opaque in the sprite; every
  theme's is 0x47 now.
- SceneTheme::windowLight: a color after petal3, so colorsNum() is 40 plus the Chase's. Themes
  with no lamp leave it out. Oj (13:51) "B everything" from "Mill window light - options.png": each
  theme its own lamp - Midnight and Calm Night FFD68C, Stormy Night FFB45A, Twilight FFDCB4 at 0x99,
  Winter Night FFA65A, Midnight Fantasy E8C8FF, Cyberpunk Night 00FFFF, Lunar Eclipse FF8C66, Neon
  City Night FFFF66 - and lamps in three dark themes with no stars: Toxic Waste B4FF64, Underwater
  Realm FFD700, Vintage Noir F0F0DC.
- drawIcon draws the house, the wheel and the wings at 1.7 units, the figure 264 by 241 units.
- At 1920 x 1080 in the container: 10 to 13.5 ms a frame (9.5 to 13 before), 57 to 68 ms for the
  first.

The mockup's theme table carried 16 of its 28 themes with comments and digit separators left in
their values, so those themes could not draw; cleaned, it draws all 28 (version 6).

Then (Oj, 14:01) "water distortion only on CPU?" - yes: off the CPU the pond was a still mirror.
Timed in the container, the CPU row pass costs 3 ms a frame at 1920 x 1080 and 13 ms at 3840 x
2160, and on Direct2D it would add a 14 MB upload a frame; Oj's display is 3840 x 2160 at 120 Hz.
Of three ways - let the CPU pass run on Direct2D, make it cheaper first, or lay the rows from kept
images on the GPU - Oj (14:12) took the third: "I'd go with C too".

- IBackend::drawImagePart(index, part, offset, opacity) and clearImage(index), on both backends
  and on Canvas. drawImage mixes a whole image in; a part is composited, premultiplied, as
  drawPixelView lays a view, because a reflection is content laid over the water.
  CpuBackend::compositeImageThroughClip is blendImageThroughClip's twin for it.
- A PixelView's subView reaches to the end of its allocation, so the first cut composited every row
  below each strip, over and over; the part's view states its own size.
- WaterReflection draws in one of two ways: drawRows, the CPU's, unchanged bit for bit, and
  drawStrips for every other backend. rippleAt is the one formula both take. Kept images 6 and 7.
  A strip is a run of rows with one shift and one opacity in 256ths: 471 at 1920 x 1080.
- Checked by forcing drawStrips on the CPU backend in the container: against drawRows the mean
  difference over the water is 0.2 of 255, the rest a half pixel of phase at the water's top - the
  strips count rows from 604.8, the row pass from 604. Direct2D's two functions are not built or
  run here.

Then (Oj, 14:44) "Step 4 is next but keep the old sprites", and (14:47) "The old mill should come
back too": MillSprite and WaterWheelSprite are back as they were, and the step 3 drawings stand
beside them under names of their own - TimberMillSprite (TimberMillPose, TimberMillColors,
drawTimberMillSmoke, -House, -Wheel, -Water and -Wings) and BucketWheelSprite (BucketWheelPose,
BucketWheelColors, drawBucketWheel). The old modules export MillPose, MillColors and
drawWaterWheel, so the new ones could not keep those names. FirTreeSprite, CowSprite and
PeekingWolfSprite stay as well; MillScene draws with none of the five old modules.

**The figures** (step 4). Four new sprites after the mockup, in its units:

- SpruceSprite: five drooping tiers, 154 units tall, each lit on the right and shaded on the left
  by a wedge clipped to the tier. The knoll firs, the shore firs - still mirrored - and the wolf's.
- BroadleafTreeSprite: nine clumps in the crown's three tones on a tapered trunk, 129 units tall.
  The two broadleaf trees take it at 0.95 and 0.85, where the scene drew three discs.
- PosedCowSprite: PosedCowPose carries facing (-1 to 1, the cow mirrored), headDrop, an optional
  stride in turns, chew and tailSwing, so step 5's walk, drink and turn are poses of it. Grazing,
  the head drops 1.15 radians and nods 19 times a cycle, the jaw chews 64 times and the tail
  swishes 15; size 0.74. PosedCowColors has no skyBehind or groundBehind: the mockup's legs are
  the body's color, the far pair a shade darker, whatever stands behind them.
- WolfHeadSprite: the head looking left, its eyes glowing. The scene slides it 20 units out from
  behind his fir from 0.1 to 0.35 and from 0.6 to 0.85 of each cycle, taking 0.0375 of a cycle
  each way, and he blinks 28 times a cycle, his eyes shut for the last 0.15 of each.
- The firs stand still, kept in the land layer as step 1 placed them; the mockup sways them.
- In the African themes GatorHeadSprite stays at the wolf fir's foot until step 5 puts the gator
  in the pond.
- 10.2 ms a frame at 1920 x 1080 in the container (10 to 13.5 before), 75 ms for the first.

**Life** (step 5, Oj 14:56 "Go on with the step 5"). The mockup's story, in its own seconds: 80 of
them over two cycles, the second half when cyclesPassed is odd (storyAt). Every motion that runs
through the whole story comes round a whole number of times in it or in a cycle.

- The cow (cowAt): grazes, lifts its head at 16, walks to the stream below the bridge from 18 to
  26 (k_cowDrinkShare 0.362 / 0.705), drinks from 28 to 40, turns at 42, walks back from 43 to 51,
  turns at 51 and grazes from 54, looking up from 64 to 69 while the wolf looks out. Rings spread
  from its muzzle every 2.6 seconds while it drinks, the last left to spread for 3.5 so they do not
  vanish at 40.
- The cow is mirrored about its feet every frame, in the moving part of the reflection; the water
  shows it where it reaches. The mockup mirrored it only while it drank, which drops the reflection
  at once when it lifts its head.
- The wolf looks out from 28 to 40, while the cow drinks, and from 64 to 71, sliding 1.5 seconds
  each way.
- Five birds in a V cross the sky from right to left from 22 to 48 (crowBody); a mother duck and
  three ducklings swim across the pond from 4 to 60 (birdBody and birdWing, duckLight and
  duckShade); a fish leaps at 14 and at 58 with rings where it goes out and comes back; by day a
  butterfly wanders over the near bank, faded by hasStars, its path coming round once a story.
- They are drawn in the mockup's order: the birds over the land, the rings after the water's
  light, the fish and the ducks after the mill, the butterfly after the near bank.
- Frames at 1920 x 1080 in the container: 10 to 14 ms while the ducks, the birds and the walking
  cow are all out.

Then (Oj, 15:36) "remove the river's outline": the river bed's stroke, a line of the land's color
0.3 toward black at 0.55 round the whole river, is gone. The near bank keeps its wet edge.

Then (Oj, 15:43) "Spread effects by layers": the weather and the fireflies are shared out over four
depths, the way the Chase layers its weather, each drawn over its own scenery.
- Far hills (bottom at the horizon, after the birds), the field (bottom 0.73, after the cow), the
  mill (bottom 0.87, after the ducks) and the near bank (to the frame's foot, last).
- A layer's weather falls in a frame whose height is its bottom row, so it stops there, with the
  frame's unit scaled by its size; fallPace = size / bottomShare keeps it falling as many of its own
  sizes a second as the mill's layer, so nearer pieces fall faster on the screen.
- Sizes 0.5, 0.75, 1, 1.3; opacities 0.6, 0.75, 0.9, 1; densities 0.4, 0.3, 0.3, 0.4 to the area
  (times bottomShare, as the frame is shorter); seeds 10 apart, past the 7 an effect reads from its
  own seed. A first try at the share of one count left the near bank too sparse.
- Fireflies 10, 8, 6, 4 in bands from 0.5 to 0.97 of the height, hazed by the parallax at each
  band's foot.
- The lightning moved from between the mill's water and its wings to after the clouds, on a frame as
  tall as the horizon: the bolt comes down behind the land and the flash lights the sky alone.

Then (Oj, 15:54) "Fireflies on the different levels blinks together": drawFireflies took no seed, so
firefly k of every layer had the same x share, the same wander and the same blink - columns of up to
four lighting at once. Fireflies gained `seed` (Oj picked it over offsetting each layer's time in
MillScene, which would have left the columns), read as the shift of both pseudoRandom calls and
added to each firefly's phase; at 0 the Chase is bit-identical (checked on all 24 themes). The
Mill's layers pass the same seed as their weather.

Then (Oj, 16:01) "Swap the wind direction in Mill only": the weather blew toward the left - the rain
leaning that way, the dust blown that way - while the mill's smoke drifts toward the right.
drawEffectLayer now draws each layer's weather in the frame mirrored about its middle
(Translation(width, 0) * Scale(-1, 1)), so nothing in the effects changes and the Chase keeps its
wind. The snow and the leaves sway with no drift, so for them only the places change. The fireflies
are not mirrored.

Then (Oj, 16:04) "Ducks lack reflection": the ducks are mirrored in the moving reflections, after
the cow, each about its own waterline; their wakes lie on the water and are left out. To share one
placement between the pond and its mirror, drawDucks split into ducksAt (a SwimmingDuck {at, size,
paddle} each, std::nullopt outside 4 to 60), duckColorsOf, drawDuckWake and drawDuck, computed once
in draw() like the cow. A duck's drawing moved up 2 of its units so its waterline is its origin, and
ducksAt kept the old row for that origin, so the ducks sit 2 of their units higher.

Then (Oj, 22:59) "Move the Sun to the left half": m_sunPos is at 0.25 of the width, mirroring the
0.75 it stood at, still 0.15 down. The sky's glow, the disc or the moon, its rays and the glitter on
the pond follow it; the clouds' orbit passes both places. The trees and the mill stay lit on their
right.

Then (Oj, 23:03) "More to the right": 0.35 of the width, picked as the middle of 0.3, 0.35 and 0.4
rendered side by side.

Then (Oj, 23:15) "The new wolf blinking pattern and losing the twitching ear is a regression
comparing to the old one": the wolf blinked 28 times a cycle, his eyes shut 0.21 s each, and his
ears never moved. The old peeking wolf shut his eyes while sin(cycleTime * 12) > 0.8 - about 4.3 s
every 21 s - and turned an ear 0.2 of a turn while sin(cycleTime * 50) > 0.95 - half a second every
5 s. The Mill runs that rhythm on story seconds, so it comes round whole numbers of times a story:
the eyes shut from 10.5 to 14.5 s of every 20, and the front ear turns 0.6 rad toward the nape for
the first 0.5 s of every 5. WolfHeadPose gained frontEarTurn, about the middle of the ear's foot;
the back ear stands behind the fir's branches, where a flick would not show. In the first look the
eyes shut from 30.5 to 34.5 and the ear flicks at 30 and 35; in the second the ear flicks at 65 and
70, and the eyes shut only as he slides back.

Then (Oj, 23:32) "Rotate the ear CCW so a twitch points it up, and turn eyes 180 degree", and
(23:37) "initially the ear should point forward, and CW twitch points it UP - like on the old wolf":
frontEarTurn is clockwise from upright. The front ear rests 0.6 rad counterclockwise, pointing
forward, and the flick turns it clockwise to upright. Each eye is its triangle turned half a turn
about its middle, the point toward the nape.

Then (Oj, 23:51) "In some ways a new mill is a regression. It has nice details but overall it's a
mess. Put the two together, we're making a good one out of them". Mocked up as A (the old house's
shape with the new trim and a light timber frame), B (the new house with the old sails) and C (A
without the timber frame and the sail lattice), beside the old and the new; (Oj, 00:08) "Take C, new
sails, remove the gutter support. Frame the door as the windows". TimberMillSprite now draws:
- the house flat to the viewer as the old one stood: a wall 116 wide and 84 tall over a stone plinth
  124 wide and 16 tall, the roof a triangle from 74 either side at -98 up to -160, with tile lines
  and barge boards, and the eaves' shadow on the wall;
- no timber frame and no side wall; the chimney behind the roof's right slope, the smoke rising from
  its top at (37, -174);
- two windows either side of the middle at -80 and an arched door in the middle, the door framed in
  timber 2.6 wide as the windows are;
- the new wings unchanged, on their hub at -126;
- the bucket wheel at (-84, -12), 42 to the rim (drawBucketWheel at 42 / 46), behind the house, with
  the trough coming from behind the wall's left side and no post under it; the spray is gone, six
  foam heaps churn at the wheel's foot, and the river over the foot stops at the plinth's corner.

**The wheel is clipped to what the house leaves in view** - left of the wall above the plinth, left
of the plinth below. The house covers it in the scene anyway, but a reflection draws the moving
wheel after the kept house, and unclipped the wheel's mirror lay over the house's. MillScene draws
the wheel before the house, in the scene and the icon; the mill's ground shadow is 80 wide, 10 right
of the middle. The icon's figure is 249 by 243 units, its base 14 units right of the middle. A 1080p
frame takes 6.5 ms here, against 6.8 before.

Then (Oj, 00:40) "Outline the bricks foundation with a mortar line, remove the roof stripes": the
plinth's joints run round its four edges too, inset by half their width so the line lies on the
stone, and the roof is its gradient alone under the barge boards.

Then (Oj, 00:47) "The mill body is a round tower", as the old mill's gradient across its body made
it read. Every height round the tower is a ring stated at its front: onRing(frontY, radius, share)
lifts a point by k_ringDrop (0.1) of the radius times 1 - sqrt(1 - share^2), and addRing lays a
ring's front into a path in 32 lines.
- the wall and the plinth are shaded by roundShading, a horizontal gradient dark at the left, lit at
  three quarters across and a little darker at the right edge;
- the plinth runs between the rings at 0 and -16, 124 across; its mortar is three rings (its top and
  bottom edges half a joint in, and the course at -8) and its two side edges, and its joints stand
  an equal turn apart, 11 bricks across the front half, a course half a brick off the other;
- the roof is a cone from the apex at -160 down to the eave's ring, 74 out with its front at -92,
  the eave's rim stroked dark 4 wide; the eave's shadow on the wall is the same ring 5 lower, as far
  across as the wall;
- the windows are 18 wide, foreshortened by the tower's turn, at 32.5 either side; the door stays in
  the middle;
- the wheel's clip steps in at the plinth's side height, 22.2 up.

Then (Oj, 01:09) "Remove the waves and the near bank outline. Offset the sun reflection to the left
and continue it up to the bridge, shrinking the far sparkles. Move the water lily to the vertical
center. Add some cat tails to the other bank":
- the glints drifting with the current are gone, and so is nearnessAt, which only they and the
  glitter used; the near bank has no wet edge stroked along its top;
- the glitter runs on a line from 0.05 of the width left of the sun, at 0.98 of the height, to just
  under the bridge's foot. Each of 80 sparkles takes a share along it, pow(r, 0.7) so fewer lie far
  off; its spread either side is (2 + 80 along^2) units, its reach (1.5 + 12.5 along) and its
  thickness (0.5 + 1.9 along), so the far ones are specks in the stream;
- the lily stands at 0.82, halfway between the stream's mouth and the near bank at its side, and is
  drawn after the mill and before the fish and the ducks, which pass nearer;
- six cattails stand at the far shore's edge, three between the cow and the wheel (0.497 to 0.528)
  and three past the shore fir (0.862 to 0.903), at 0.7 of the size their row gives, 2 of their
  units into the water, swaying as the near ones do and mirrored in the moving reflections.
  drawCattail is the near bank's cattail drawing at a scale; farShoreAt and nearBankTopAt read
  rowAlong.
- the footnote's order of the mill's parts was the merge's leftover - the wheel goes before the
  house - and is put right.

Then (Oj, 01:18) "Put the lily close to the near bank at the point where the bank line is at its
lowest", and (01:19) "Transform the lily to lay flat on the water surface": the near bank's smooth
line dips lowest at 0.487 of the width, 0.976 of the height. MillScene draws the lily in its frame
squashed to k_lilyFlatness (0.35) of its height about the lily's middle, the rings' ratio on the
water being 0.3, so the pad and the flower lie on the water and the bob shrinks with them. It stands
at (0.487, 0.958), where the flattened pad, 22 units round and bobbing 3 either way, keeps about 2
units clear of the bank at its lowest. Nearer than the ducks again, it is drawn after them, just
before the near bank.

Then (Oj, 01:25) "use one of the flowers colors for the lily and foliage for the pad": the pad is
treeLeavesBase, the trees' foliage, and the flower petal2, the pinkish one of the three the near
bank's daisies wear. Nothing reads lilyPad and lilyFlower now. Cherry Blossom's foliage is its pink
blossom, so its pad is pink under a deeper pink flower; Warm Orange Fall's pad is autumn orange.

Then (Oj, 01:34) "clip the water mill to keep only the above the water part": the wheel's clip,
beside the house, stops at the foot's row as well, and the drops running down its left side stop
there too. The river drawn over the wheel's foot at 0.62 is gone with what it covered, and
TimberMillColors::river with it; the moving reflection mirrors the part above the water alone, as it
clips below the foot anyway.

Then (Oj, 01:37) "use the water reflection distortion row shift for the water sun sparkles":
WaterReflection exports rippleShiftAt(ripples, frame, y), the shift rippleAt gives the row, with the
water's top and the frame's bottom as drawStrips takes them. MillScene builds its Ripples once,
hands them to the reflection and to drawWaterLight, and each sparkle moves by its row's shift.
Frames before and after differ only on the sparkles' path.

Then (Oj, 01:43) "The sparkles use the sun shine color that's already there and not their own": they
are drawn in sunGlow, the color the sky's glow round the sun takes, at its own opacity as
riverReflect's was. Midnight's riverReflect was black at 0.24, so its sparkles hardly showed; in
sunGlow they are its moonlight blue. Nothing reads riverReflect now.

Then (Oj, 01:46) "distort their shape too": a sparkle is one path of slices, one for each pixel row
it covers, cut at the rows' edges, each moved by rippleShiftAt at its row's middle, so its edges
break as the reflection's rows do. A sparkle whose twinkle is at or under 0 is skipped, as it drew
nothing.

Then (Oj, 01:49) "For the duck water trail use the foam color": DuckColors::wake is the theme's
foam, at the 0.7 drawDuckWake gives it, where it was riverWave; the rings the cow and the fish leave
keep riverWave.

Then (Oj, 01:51) "and for the concentric waves": the rings the cow's muzzle and the jumping fish
spread are drawn in foam too. riverWave is left to the scene's readout, its series ink.

Then (Oj, 01:54) "Add the glow around the sun reflection area. Reduce a sparkle length, increase the
amount": seven glows lie along the sparkles' path under them, in sunGlow at 0.3, each (6 + 40 along)
units high and over twice as wide (xRatio 0.45), so the light lies flat on the water and widens as
it comes near; they keep still while the sparkles ripple. The sparkles reach (1 + 7 along) units
either side, from (1.5 + 12.5 along), and there are 150 of them, from 80.

Then (Oj, 01:59) "reduce a sparkle height": a sparkle is (0.4 + 1.1 along) units high, from (0.5 +
1.9 along) - about 2.7 pixels at the near end at 1080p, from 4.3.

Then (Oj, 02:03) "Move the sun to match the reflection": the sun stands at 0.3 of the width, over
the near end of its path, which starts under it rather than 0.05 to its left; the path stays where
it was, and frames before and after match below the horizon to the pixel.

Then (Oj, 02:13, with a shot of the far hills' trees in Cherry Blossom) "The distribution is far
from perfect. That's for the sparkles too": a pseudoRandom share for each tree and sparkle fell in
clumps and left gaps. spreadShare(index, count, seed) gives each its own stretch of 0 to 1 and a
place within it, up to 0.4 of the stretch off its middle. The far hills' trees take their x from it;
a sparkle takes its share along the path from it, and its share across from the golden ratio's
turns, i * 0.618034 plus up to 0.08 of jitter, so the ones next to each other along the path stand
apart across it.

Then (Oj, 02:19) "Now the far trees form a straight sine-like line. Split into groves": spread
evenly along the hills and each a little down from their top, the trees traced the hills' line. They
stand in seven groves now, spread along the hills by spreadShare, each 0.04 to 0.07 of the width
across, 0.014 to 0.024 of the height down the slope, with 8 to 14 trees. A grove's trees fill its
oval as sunflower seeds fill a disc - the t-th at sqrt((t + 0.5) / count) out and t golden angles
round, the grove's start turned and each tree's nudged a little - and all the trees are drawn far to
near. A first try that set each tree further down the nearer it stood to its grove's middle drew
every grove as an arc.

Then (Oj, 02:28, with a shot of the scene in Cherry Blossom: green boxes over four stretches of the
hills, red crosses over the groves at the frame's sides): the groves stand in the four boxes - 0.185
to 0.288 of the width, 0.321 to 0.401, 0.431 to 0.608 and 0.748 to 0.894 - each filling its stretch
across, with 220 trees to a frame's width, so 23, 18, 39 and 32. The two groves by the mill, left
unmarked in the shot, went with the crossed ones. A grove reaches 0.025 to 0.035 of the height
down its hill, and never past 0.7 of the hill's height above the horizon: the hills by the bridge
are low, and further down the right knoll hides the trees' feet. A try that went deeper set a row
of trees on the horizon where the hill was too low, and the knoll cut the right grove's lower trees
in half.

Then (Oj, 02:50) "The far trees may use a simplest rectangle for the trunk": a far tree's trunk is a
box in bark, 6 by 22 of its size units, standing on its foot. drawTrunk's flared foot, bark to
barkShade gradient and grooves were a pixel or two across at this size; at 3840 by 1975 the trees
read the same, and only 3,700 pixels change. MillScene no longer imports TrunkSprite.

Then (Oj, 03:01) "Reduce density": 150 trees to a frame's width, from 220, so the four groves hold
15, 12, 27 and 22. They keep their stretches and their depth down the slope; the sunflower layout
spreads the fewer trees over the same oval.

Then (Oj, 03:03, with a shot of the scene in Clear Day at 3840 by 1975: red crosses over the three
cattails on the far shore past the fir and over the bottom edge at 0.27 of the width, green arrows
at the pond's left shore and low on the near bank at the left): the three cattails stand on the
pond's left shore, at 0.168, 0.186 and 0.204 of the width, with the heights and sways they had. The
cattails across the pond are two rows, k_leftShoreCattails on k_leftShore and k_farShoreCattails on
k_farShore, and drawShoreCattails walks each on its own line; farShoreAt had no caller left and is
gone. The cross at the bottom edge was the third daisy, 52 units under the near bank's top at 0.27,
which put it under the frame's bottom at 16:9 and wider. It stands at 0.087, 56 units down, where
the arrow points; it keeps its place in k_bankFlowers, so the other daisies keep their petal angles
and sways.

Then (Oj, 03:23) "lower the gutter so the water jet actually reach the wheel. Move the overlapped
tree off", and (03:25) "no, their too close. lift back the gutter and extend the jet": the trough
keeps its mouth at (-86, -78); the jet ended 14 units under it at the mouth's left, about 8 units
over the buckets' tips (45.7 from the axle). It falls 26 units now, bending from the mouth's left to
16 units out, and its foot lands a unit or two into the buckets at the wheel's upper left, where the
drops start; it thins from 5 units to 4 on the way. Lowering the trough 8 units to meet the wheel
left a unit between its underside and the buckets, too close.

The broadleaf standing behind the wheel and the trough, at 0.58 of the width, stands at 0.53, on the
same row (0.70) and at the same size. Of the spots tried - 0.47, behind the grazing cow; 0.515 a row
further off and smaller; 0.40 above the cow - it is the nearest that nothing covers: over a whole
story at 960 by 494, sampled every half second, the sails, the wheel and the cow never cross it, and
only a far-shore cattail's head sways over the edge of its shadow.

Then (Oj, 03:28) "add some steam forming where water hits the wheel": eight puffs in the foam color
rise from where the pour lands, (-14, 25.5) from the trough's mouth, which the pour's foot is now
drawn round. Each rises 16 units over its life, grows from 2 units across to 8 and fades in fast and
out slowly, at 0.4 at most; it leans by sin(index * 2.4), from 2 units against the wind to 14 with
it, so most drift right with the smoke. They rise 16 times a cycle, a whole number, so nothing jumps
when the cycle wraps. Drawn after the pour and before the drops, and left out of the mirror with the
pour.

Then (Oj, 03:34) "return simpler sails and the roof stripes": the sails are the merge mockup's C
ones again - a cloth from (4, -40) to (30, -115) in wingFabric at 0.72, its outer edge a 2-unit rod
in timber at 0.85, a stock 120 long tapering from 7 units to 6 with its left 2.2 units in
timberShade, and a hub of 9 units round a 4-unit one - in place of the lattice sails with their bars
and gradient cloth. The hub stays at 126. The roof's tile rows are back as rings round the cone,
every 8 units down its front from -150 to -102, each as wide as the cone at that height, in
roofShade at 0.45, 1 unit wide - the triangle roof's straight rows, bent to the round tower. The
footnote's line that the Mill's wing frames were bark, outlined in barkShade, was stale since the
merge: its timber is bough, and nothing is outlined.

Then (Oj, 03:41, with a shot of the cow drinking in Clear Day: her muzzle and its rings on the
grass) "The cow is drinking the greenery. Fix that by moving her close to the camera overall - that
way she'll always have a nice reflection": she grazed at (0.445, 0.718) and drank at (0.362, 0.705),
beside the river below the bridge, where the river's east bank ran about 0.03 of the width short of
her muzzle. She grazes at (0.458, 0.751) and drinks at (0.375, 0.747) now, along the pond's far
shore: drinking, she stands a few pixels above the shore by the river's mouth, facing left, where
the shore rises toward the river, so her muzzle and its rings lie on the water; grazing, she stands
0.02 of the height above the shore, so her muzzle stays on the grass, about 6 pixels short of the
water at 4:3, where her head reaches furthest. Her feet are a share of the height above the water
either way, so her reflection shows under her the whole story. Nearer, she is drawn about a fifth
larger. Checked drinking at 2560 by 1080, 1600 by 1200 and 3840 by 1975. The wolf's fir took its row
from hers, 0.018 behind; it keeps its row, 0.70, as a number of its own.

Then (Oj, 03:47) "Increase the sun glow on Clear Day, decrease sparkles opacity for all themes":
Clear Day's sunGlow is 0xA0FFFFFF, from 0x64FFFFFF - 0.63 of white round the sun where it was 0.39.
The Chase sets that color's opacity to 0.65 itself (withOpacity), so its frames stay the same to
the byte; in the Mill the glow on the sky, the glow along the sun's path on the water and the
glitter all take the theme's opacity, so on Clear Day all three grow by 1.6. A glitter is
k_glitterOpacity, 0.5, of the sun's glow at its brightest now: half what it was in every theme, and
0.8 of it on Clear Day, where the glow grew.

Then (Oj, 03:53) "move the cow a bit further. give her a tuft to munch on - there's one in the
chase": she grazes at (0.458, 0.742), from 0.751 - 0.029 of the height above the shore where it was
0.02, a little smaller, her muzzle further from the water and her reflection still showing her back.
She drinks where she did; further off, her muzzle would not reach the water. drawCowTuft draws three
blades from one root as the Chase's tufts are drawn, the middle 20.5 of her units high and the outer
two 16, 5.5 out at the tips and 2.4 wide, in the Chase's grass hazed for its row, rooted 58 of her
units ahead of where she stands to graze and 6 nearer, so the blades rise into her muzzle when her
head is down. It is drawn after her and stays when she walks off to drink.

Then (Oj, 03:56) "The large one, from the obstacles props": the cow's tuft is the Chase's grass
patch, the trail obstacle the wolf trips through - eleven curved blades in three rows, bladeDark at
the back, bladeMiddle, bladeLight in front, 33 units tall. drawGrassPatch moved out of
ChaseScene.cpp into a sprite module of its own, ClaFi.PathArt.GrassPatchSprite, taking
GrassPatchColors { dark, middle, light } where it took the ChaseTheme, so the Mill can haze the
three for its row; the Chase hands it the theme's three blades and draws as it did, the same to the
byte over eight cycles a second apart and at the patch's run at 960 by 540. In the Mill the patch is
rooted where the three blades were, 0.8 of the cow's units to its unit (k_cowTuftSize), so it stands
about 26 of her units tall round her muzzle, unbent. The project's shared items list the two files
under PathArt\Sprites. In Calm Night the theme's blades are a bright green against the dark field,
as on the Chase's trail.

Then (Oj, 04:07) "Make the Paper sketch glow visible, darken sky top and river for that": Paper
Sketch's sunGlow was 0x28B4AA96, a pencil gray darker than its paper sky, so the glow only shaded
the sky round the sun a little, and the light on the water - its glows and glitter take the same
color - was lost on the pale river. Darkening the sky top and the river alone left the glow unseen
and took the Mill sun's rays with it, their gray being the sky's then; Oj picked the option that
also turns the glow paper white. Paper Sketch now has skyTop 0xFFA8A293 (from 0xFFD4CFC1), riverTop
0xFF8798A2 and riverBottom 0xFF73848E (from 0xFFB4C8D2 and 0xFFA0B4BE), and sunGlow 0x80FFFFFF. The
theme is shared: the Chase's Paper Sketch sky is darker at the top and its sun's gray halo is a
white glow; the haze over both scenes' mountains, which mixes skyTop in, is a little darker; the
readout's field, riverBottom, is darker, and its ink stays the dark one.

Then (Oj, 04:15) "and the smaller tufts you may reuse instead of the grass dents": the meadow's 900
short strokes, each leaning a quarter of its length to the right, are tufts as the Chase's lawn
draws them - three blades from one root, the outer two 8 high and 4 out, the middle 11 - scaled so
the middle blade is as tall as the stroke was, (1.5 + 5 depth) units times 0.6 to 1.2. They keep the
strokes' places, colors, opacity and width (k_meadowTufts, from k_meadowBlades).

Then (Oj, 04:20, with a shot of Clear Day at 3840 by 1975) "Only vast amount of them is not
visible": most tufts were too faint to see - 0.35 to 0.7 opaque, down to 0.6 pixels wide and 1.5
units tall at the horizon. Of three tries (the sheet Mill tuft visibility.png) the strongest went
in: 1200 tufts, from 900, 0.85 opaque at the horizon to 1 at the bottom, (2.5 + 7.5 depth) units
tall times 0.6 to 1.2, from (1.5 + 5 depth), and at least 1 pixel wide, 1.8 units at the bottom. In
Calm Night the theme's greens make them bright against the dark field.

Then (Oj, 04:32, with a shot of Calm Night at 3840 by 2160) "On calm and stormy nights small tufts
shouldn't shine": the meadow's tufts take the Chase's grass and its trail patch's bladeMiddle and
bladeDark, and the night themes keep the day's bright greens in the two blades - lit on the Chase's
trail, shining on a dark field. By night a tuft is the field's own color at its band, landAt, a
shade darker - 0.2, 0.3 and 0.4 of the way to black for the three kinds - mixed in by hasStars, so
all nine themes with stars take it: Midnight shone as Calm and Stormy Night did, and Cyberpunk
Night's meadow tufts, magenta from its trail patch, are its blue field darker. Day themes draw as
they did, to the byte. The cow's grass patch keeps the blades' colors.

Then (Oj, 04:36) "and the cat tails should not too. try to use reeds colors from chase for all
themes": the cattails, on the near bank and across the pond and in the water, take the Chase's reed
colors, theme.chase.reedStem and reedHead, where they took the scene's reedStem and reedHead; by
night those are a dark green stem in a dark field and a brown head. The light down a head is the
head's own color at 1.25 of its luminosity, at 0.8, as the Chase's reeds light their heads' tops,
where it was the head a quarter of the way to the sun's disk - by night the moon, which lit it.
Nothing reads the scene's reedStem and reedHead now.

Then (Oj, 04:41) "for winter use the gray ones there and there": Winter Frost's Chase reeds take the
gray ones the Mill's cattails wore in it, stem 0xFF64788C and head 0xFF465A6E, where they were a
light gray stem, 0xFF9EAEAC, and a brown head, 0xFF785132; both scenes read them, so the Chase's
roadside reeds and the Mill's cattails are gray-blue in it now. The well-lit generator's
well_lit.json in Claude Output holds them too - WinterFrost ReedHead and a world.reedStem of its
own, as Warm Orange Fall has - so a run keeps them; the file before is
well_lit.before_winter_grey_reeds.json. Winter Night keeps its gray stem and brown head.

Then (Oj, 04:49) "Icier, closer to the other grass, and the other grass closer to them": in OKLab
the reeds stood at hue 249, a slate blue, and Winter Frost's grass - its tufts, front grass and the
three blades - at 165 to 179, a teal green. Each moved 25 degrees toward the other: the reeds to 224
and 0.1 lighter (stem 0xFF769AA8 at L 0.66, head 0xFF537886 at 0.55), the grass to 190 to 205 with
0.85 of its chroma and its lightness kept (grass 0xFF81ABB0, frontGrassDark 0xFF6C9895, bladeDark
0xFF5F9697, bladeMiddle 0xFF80B5B7, bladeLight 0xFFB0D9D7). Both scenes read them; well_lit.json
holds all seven for Winter Frost, the file before as well_lit.before_winter_icy.json.

Then (Oj, 04:53) "whiter near bank land": the near bank is hillBottom, 0.05 toward black, darkening
0.18 more to the frame's bottom - in Winter Frost a gray blue under a white field. On snow it is now
hillBottom 0.7 of the way to hillTop, the snow on the hills, by hasSnow, then darkened as before:
Winter Frost's bank is nearly white, Winter Night's the moonlit field's blue, and Arctic Dawn's,
whose hills are sand, is the sand where it was gray. Themes without snow draw as they did.

Then (Oj, 04:55) "Night plants too": Winter Night's plants go the way Winter Frost's went. Its reeds
had a gray-blue stem, hue 233, and a brown head, hue 55; both are hue 224 now with a little more
chroma, the stem at its lightness (0xFF70909D) and the head 0.11 below it, as in Winter Frost
(0xFF537886 there, 0xFF4D6E7B here). Its grass and front grass, already near the frost's hue, move
up to 207 and 196 with 0.9 of their chroma (0xFF527B81, 0xFF456B6B), and its three frosty blades
turn from a green white, hue 144, to an icy one, hue 200 (0xFFADCACC, 0xFFCCE3E4, 0xFFEAF8F9). Both
scenes read them; well_lit.json holds all seven for Winter Night, the file before as
well_lit.before_winter_night_icy.json.

Then (Oj, 05:02) "use the other color for lily - one of the outer flowers": the lily's flower took
petal2, the pink daisy's color. Of the other two daisies' colors Oj picked petal3, lilac in Clear
Day and Calm Night, over petal1, the near white (the sheet Mill lily flower options.png). In Cherry
Blossom the pad is the theme's pink tree leaves, and petal3, a paler pink, shows little on it;
petal2 was the only one that stood out there.

Then (Oj, 05:08) "return the previous brown to reeds tails for the winter themes, keep icy stems":
the reeds' heads in Winter Frost and Winter Night are their brown again, 0xFF785132 and 0xFF795034,
on the icy stems, 0xFF769AA8 and 0xFF70909D, in both scenes; well_lit.json's two ReedHead entries
with them, the file before as well_lit.before_winter_brown_heads.json.

Then (Oj, 05:11, with a shot of Golden Hour at 3840 by 1975) "Make the near stems much darker": the
Chase's reed stems are drawn the size of the Chase's reeds, and the near bank's cattails, the
scene's largest plants, showed them pale - a yellow green in Golden Hour. drawCattail takes a
darkness, the share of the way to black its stem and its leaves go (the leaf in shade goes 0.25
further, as before); the near bank's nine are k_nearCattailDarkness, 0.5, of the way, and the
cattails across the pond and their reflections keep the Chase's color. Every theme takes it: Winter
Frost's and Winter Night's icy stems are a dark slate on the near bank.

Then (Oj, 05:18) "I meant the near grass which invisible but darker near tails are welcome too - it
gives depth, only with lesser strength and the heads should dim along": the near bank's grass took
the Chase's grass and frontGrassDark as they were, and where they are as light as the bank - Golden
Hour's grass at Oklab lightness 0.59 on a bank at about 0.6 - the blades could not be told from it.
Both shades now go down together, in Okhsl lightness, until the lighter is k_nearGrassContrast,
0.14, below the bank's top color; where they are darker than that already - Summer Sunset, High
Noon - they are as they were. The near cattails are 0.3 of the way to black, from 0.5, and their
heads go the same way with them, the light down a head lit from the dimmed head.

Then (Oj, 05:26) "Lower the windows, outline the chimney with mortar": the windows' middles are at
-68, from -80, so their tops stand 10 units under the eave's shadow where they touched it. The
chimney's stack and its cap are outlined in mortar as the plinth is, half a joint in from each edge,
in stoneCrack at 0.6 and k_jointWidth wide; k_jointWidth, 0.9, is the sprite's own constant now, the
plinth's and the chimney's, where the plinth kept it to itself. The cone covers the stack's foot and
the line along it.

Then (Oj, 05:30) "Fix the fish contrast, move nearer to the center": a fish was the Chase's light
stone a third of the way to riverTop, about the water's own lightness in the day themes, so in Clear
Day it could not be seen on the water. Its color keeps that hue and takes a lightness
k_fishContrast, 0.3, below the water's - riverTop and riverBottom halfway - in Okhsl lightness, or
0.3 above it where the water is darker than 0.5, as by night and in Cherry Blossom. The two jumps
leave the water at (0.53, 0.88) and (0.46, 0.85), from (0.56, 0.86) and (0.42, 0.81), nearer the
pond's middle.

Then (Oj, 05:37 and 05:40, with a shot of the Chase in Golden Hour) "which color the flower stems
use?" - the Chase's grass, which the near bank's lowered grass no longer matched - and "On the same
theme, the chase gras and flower stem looks OK": the Chase's lawn is the hills' top color giving
way to their foot's down to the frame's bottom, so its rows are lighter than the Mill's near bank
was, which was the foot's color 0.05 darker, going 0.18 darker still to the bottom; on it the
Chase's grass was the bank's own lightness. The near bank is colored as the Chase's lawn is at
those rows now: k_nearBankTopShare, 0.63, of the way from hillTop to hillBottom at its top,
hillBottom at the frame's bottom, and on snow both 0.7 of the way back to hillTop. Its grass and the
daisies' stems are the Chase's grass and frontGrassDark as they are, and k_nearGrassContrast and
nearBankColor are gone.

Then (Oj, 05:50) "That's a good intention, but poor implementation. How to use layers for depth: the
darkening rule is associated with the layer, and applies to every object on that layer, except...
except the objects that emit their own light". The darker bank of step 1 came from the mockup,
hillBottom 0.04 to 0.22 of the way to black, a shade on the ground alone, so the grass drawn on it
lost its contrast, and the grass and the near cattails were then darkened each by a rule of their
own. The near layer has one rule now, nearLayerColor, and everything drawn on it takes it: the
bank's ground, its grass, its cattails' stems and heads, its daisies' stems, petals and hearts, and
the butterfly over it. The fireflies give light and are drawn as they were; the weather falling over
the near bank is left as it is. drawCattail takes the colors it draws in, CattailColors, and
k_nearCattailDarkness is gone.

A sheet of one flat share for the layer, 0.15, 0.25 and 0.35 of the way to black, drew Oj's answer
"I like how the steams getting darker, and don't like how the snow getting gray - the transform
should be weaker for lighter tones". A color goes k_nearLayerShade, 0.6, times its darkness - one
less its Okhsl lightness - of the way to black: a mid tone at lightness 0.5 goes 0.3, as the near
cattails did; a snow white at 0.95 goes 0.03 and stays white; a dark tone at 0.25 goes 0.45.
Darkening toward black keeps a near white's color as faint as it is, where lowering its Okhsl
lightness would grow it, as the front hill showed on 2026-11-10. Asked whether snow should be kept
out of the rule, Oj did not answer; snow takes the rule like everything else, and the weighting
keeps it white.

Then (Oj, 06:38, with a shot of Summer Sunset) "In this theme the stems are too dark now": Summer
Sunset's grass and reed stems are near black already, 0xFF113100 and 0xFF183800 at Okhsl lightness
0.18 and 0.20, so the darkness weighting took them 0.49 and 0.48 of the way to black, the most of
any tone; the night themes' banks, at about 0.2, went as far. A color goes k_nearLayerShade, 0.6,
times its lightness or its darkness, whichever is less: mid tones go the most, 0.3 at 0.5, and every
tone from 0.5 up goes as it did, so Golden Hour's stems and the snow are as they were. Summer
Sunset's grass goes 0.11 and its stems 0.12, its bank 0.25, Clear Day's grass 0.18, and Calm Night's
bank 0.12 where it went 0.48.

Then (Oj, 06:47) "That's not what I meant - they are too dark initially, and that because they were
hand tuned for the near bank without a general darkening rule", and "I put "In this theme" there for
a reason": Summer Sunset's grass, dark blades and reed stems were taken 0.12 darker in Oklab L by
hand in the Chase on 2026-11-13, 0xFF235502, 0xFF214A00 and 0xFF335A19 becoming 0xFF113100,
0xFF0F2800 and 0xFF183800, so the near layer's shade fell on a darkness laid in already. A sheet of
that darkening half undone and undone, in the Mill and the Chase, drew "the near layer gets too much
dark, let's fix that first", and the weighting of mid tones above is undone: the shade goes by
darkness again.

A sheet of the near layer at 0.6, 0.45, 0.35 and 0.25 in six themes: Oj took 0.25, noticeably darker
already where the sheet called it barely darker - Golden Hour's bank at Oklab L 0.61 against the
meadow's 0.67 behind it. k_nearLayerShade is 0.25: a mid tone goes 0.125 of the way to black, Summer
Sunset's grass at Okhsl lightness 0.18 goes 0.2. On snow the bank stays lighter than the meadow,
Winter Frost's at 0.92 against 0.80, as its snow lies 0.7 of the way to the hills' top and the shade
all but passes near white by; asked whether it should start from the meadow's snow at its row, Oj
kept it whiter.

Then the sheet of Summer Sunset's darkening at 0.25, kept, half undone and undone, in the Mill and
the Chase: Oj (07:29) "Half undone". Its grass is 0xFF114400, its dark blades 0xFF113A00 and its
reed stems 0xFF234903, 0.06 darker in Oklab L than before 2026-11-13 where they were 0.12, chroma
and hue kept. The Chase has no layer shade, so its front grass, lawn tufts and verge stems in Summer
Sunset are 0.06 lighter. The generator's OVERRIDES hold them, generate.py's earlier state kept as
generate.before_sunset_half_stems.py.

Then (Oj, 10:21) "drop the "lesser light tones darkening" part from the near layer rule": every
color on the near layer goes k_nearLayerShade, 0.25, of the way to black, whatever its lightness. A
mid tone goes twice as far as it did, 0.25 where it went 0.125, and near whites go as far as
anything: the snow on the bank and the daisies' petals turn gray. Winter Frost's bank comes down
from Oklab L 0.91 to 0.74, darker than the meadow behind it where it was lighter, Winter Night's
from 0.71 to 0.61, Golden Hour's from 0.58 to 0.52 and Clear Day's from 0.38 to 0.36.

Then (Oj, 10:26) "return back with lesser white tones lessering": a sheet of the darkness rule with
a floor, a color going 0.25 times its darkness and never less than 0.0625, 0.125 or 0.19, drew "I
figured out what i don't like with simple darkening - it not just darkens, it reduces saturation.
Why is that?". Blending toward black scales the red, green and blue alike, so the hue and the HSV
saturation hold, but in Oklab the chroma falls in step with the lightness, about 0.19 of it at 0.25:
Clear Day's grass 0.103 to 0.082. Okhsl saturation, which measures chroma against what the hue holds
at that lightness, holds for dark greens (0.94 to 0.92) and falls for light colors, which find more
room as they darken: a daisy's heart 0.92 to 0.75, a pale blue snow 0.48 to 0.11, the snow going
gray.

Sheets of the blend against Okhsl lightness lowered with its saturation kept (pale tints turn
bright: cyan, violet and pink petals, blue snow), against Oklab lightness lowered with its chroma
kept (greens deep, whites pale), then of Oj's "Okhsl lightness and saturation both lowered by the
same factor" and of half the chroma drop, the last over the whole scene, drew "put in okhsl
saturation with lightness lowering". A color on the near layer keeps 0.75 of its Okhsl lightness
and 0.75 of its Okhsl saturation, k_nearLayerShade being the share it loses, and its hue and alpha.
The lightness comes out as the blend's, near enough. Clear Day's bank goes to Okhsl saturation 0.69
and Oklab chroma 0.068, where the blend left 0.90 and 0.088. Near whites keep much of their tint, as
Okhsl gives a near white's faint tint a high saturation: a petal of 0xFFF9FEFF stands at saturation
1.00 with chroma 0.005, and Winter Frost's snowy bank takes chroma 0.058, a light blue, where the
blend left 0.017. The frame takes no longer to draw.

**High Noon's mill is sun-bleached** (Oj, 2026-11-15, with a shot of High Noon's mill, "Calm the mil
colors"; from a sheet of its own colors calmed, sun-bleached ones and Clear Day's, "I like B, where
did the roof strips go?"). Its walls were sienna over saddle brown, its roof dark red and firebrick,
its sails a slate blue at 0x88 and its wheel a dark slate gray, named web colors. They are a pale
wood, millBodyTop C39A72 over millBodyBottom 8C6849, a faded terracotta roof, a cream canvas,
millWingFabric CCEAE3D4, and a weathered wooden wheel, millWheel 6E5A48.

The roof's tile rows are drawn in roofShade, millRoofBottom taken 0.18 darker at 0.45, as drawRoof
takes millRoofTop for the lit side of its round shading and millRoofBottom for the dark side. High
Noon had them the other way round, 8B0000 over B22222, so the rows were about the roof's own color
and vanished, and B on the sheet copied that order. millRoofTop is A45C4B and millRoofBottom 7A3E32
now, the roof lit on the right as on the other mills, and the rows show. Cherry Blossom's roof
stands the same way round, 8B0000 over CD5C5C, and its rows are lost too. The fields' names say top
and bottom, where the sprite reads them as lit and dark.

Then (Oj, 11:26, with a shot of the Mill in High Noon) "make the dark near field sprouts lighter":
High Noon's grass and frontGrassDark, 1D3F00 and 153400, were taken 0.13 darker in Oklab L on
2026-11-14 to stand off the Chase's lawn, and the Mill's near layer darkens them again, so its
blades stood at 0.28 on a bank at 0.41. A sheet of them half and all the way back, and a step past,
in the Mill and in the Chase, as the two share them; Oj took half back: grass 2A520A and
frontGrassDark 23460C (0.39 and 0.35), the Oklab midpoints of the two. The Mill's blades stand at
0.33, and the Chase's front grass is 0.065 lighter, still clear of its lawn. The generator's
OVERRIDES hold them, generate.py's earlier state kept as generate.before_highnoon_half_grass.py.

Then (Oj, 11:36, with a shot of Cherry Blossom's mill) "calm the mill": it had sienna over saddle
brown walls, as High Noon had, under a roof of 8B0000 over CD5C5C, lit on the left and its tile rows
lost, lavender sails at 0x88 and a dark slate wheel. From a sheet of its own colors calmed, High
Noon's mill and a pale stone one, Oj took the pale stone: millBodyTop D8CABD over millBodyBottom
A0928A, a dusty rose roof lit on the right, millRoofTop C08A88 and millRoofBottom 845655, so its
rows show, a white canvas, millWingFabric CCF3F1F4, and a gray weathered wheel, millWheel 7A6E66.
THEME_EDITS 'CherryBlossom' holds them, theme_edits.py's earlier state kept as
theme_edits.before_cherry_mill.py.

**The mill's tower is a barrel** (Oj, 2026-11-15, "give the mill body a barrel shape"; from a sheet
of it 4, 8 and 12 units narrower at its top and foot, "6 bulgier in the middle"). Its radius is
k_wallReach, 58, at its top under the roof and at its foot on the plinth, as it was, and
k_wallBulge, 6, more at its middle, halfway between k_wallTop and the plinth's top, along a
parabola: wallReachAt. The wall is filled as wallOutline, its sides drawn by addWallSide in
k_ringSteps steps, and shaded across its middle's 128 units. At 64 it stands 2 past the plinth.

The wheel is kept to what the house leaves in view by a clip whose edge follows the barrel's left
side down to the plinth, where it was the straight k_wallReach. The eave's shadow is the full ring
clipped to wallOutline, where it was cut at the wall's share of the eave's reach. The frame takes no
longer to draw.

**The cow's legs are rounded rectangles** (Oj, 2026-11-15, "Make the cow's legs rounded rectangles";
from a sheet of corners 2, 3.5 and 4.75 round, the tops tucked under the body, "B, the other caps
too"). A leg is 9.5 units wide from top to sole, where it narrowed from 11 at the hip to 8, and its
corners are 3.5 round at both ends. Its top stands 5 above the hip, so a near leg, drawn over the
body, shows its rounded top on the belly, and a far leg's is hidden behind the body. The hoof is the
leg's foot below 26, the same rounded shape clipped and filled in the hoof's color, where it was a
square box.

Then (Oj, 12:00) "C, all caps, and move the body a little up away from the legs"; from a sheet of
the body 2, 4 and 6 units up, "A - 2 up". Both ends of a leg are fully round, k_endRound being the
leg's half width. The body, its spots and udder, and the tail stand k_bodyLift, 2, higher over the
legs, which keep their hips and soles. The neck rises with them as the head comes up, k_bodyLift
times one less the smooth step of the head's drop from k_headUp, 0.1, to k_headGrazing, 1.15, so at
a drop of 0.1 it meets the lifted body and from 1.15, grazing and drinking, it stays where it was
and the muzzle still reaches the grass and the water.

Then (Oj, 12:10) "round her neck slice": the neck was a quadrilateral, 24 tall at its root inside
the body and 19 at its end inside the head, and its corner at the shoulder stood up past the body's
outline as a point once the head dropped. Rounding its corners at the head and at the back left
dents in the outline, and so did rounding the shoulder corner while she looks ahead, when it lines
up with her back; from a sheet of that corner 5, 8 and 11 round once the head drops, Oj answered
"give the neck const thickness (remove widening), make the neck shorter towards the head and as
rounded as edges allow". A sheet of the neck 3, 6 and 9 shorter, its root sliding down the chest so
the muzzle still reached the ground, drew "the head doesn't move - the gap grows", the shoulder's
dip growing as the root slid, and then "head stays, gap stays": the neck keeps its length.

The neck runs from k_neckRoot, -8, to k_neckEnd, 16, where the head hangs, k_neckHalfThickness, 10,
either side of its axis all along. Its corner at the shoulder rounds off by the half thickness, as
far as its edges allow, over the first k_shoulderRounds, 0.4 radians, of the head's drop past
k_headUp, so looking ahead it is square and meets the back, and from a drop of 0.5 on it is round.
Under her throat the neck's level lower edge meets the chest at an angle while she walks, where the
widening filled it.

Then (Oj, 12:30) "try without a neck with the head disjointed", (12:32) "round the head where the
neck should be", and from a sheet of the head's back rounded out 5, 8 and 11, "C - half circle". The
neck is gone. The head hangs from a hinge at the body's front, k_headReach, 16, ahead of it, turned
by the head's drop, the hinge rising with the body as the head comes up and staying down for the
muzzle to reach, as the neck's root did. The back of the head is a half circle 11 round across its
22 units, an arc where it was a straight cut. Looking ahead it touches her shoulder, and with her
head down it hangs at her chest with a sliver between.

Then (Oj, 12:40) "Make her wage her tail all the way up to her back and back": the tail turns about
its root at the top of her rump, from hanging down, round behind her and over the top, to along her
back, k_tailSweep, 4.45 radians, and back. PosedCowPose tailSwing keeps its range, -0.25 hanging
down to 0.25 lying along her back, where it swished the tail's tip 6 units either way; the Mill
drives it as before, 0.25 times the sine of k_cowSwishes, 15 a cycle, so a wag up and down takes 2.7
seconds. The tail's shape, its bow and its tuft turn with it as one, and it is drawn after the body,
so it lies over her back at the top of a wag, where it was drawn behind the body.

Then (Oj, 12:47) "slowly, with changing curvature so only the tip reaches", and from a sheet of the
tip landing close behind the root, a hand along her back and far along it, "C - low wide arch", with
a wag of 8 seconds. The tail is an arc 35 units long from its root, drawn as one cubic. Its root's
angle and its bend ease from k_tailHanging, 0.6 radians behind straight down and bending 0.75
forward, to k_tailOnBack, 3.613 and 1.654, where the tip lands about 30 units along her back with
the tuft resting on it. The root's angle follows the raise and the bend follows its square, so the
tail swings out behind her nearly straight and curls over only near the top. The tuft points the way
the tip does. k_cowSwishes is 5 a cycle, so a wag up and down takes 8 seconds. tailSwing keeps its
range, -0.25 hanging down to 0.25 arched over her back with the tip on it.

Then (Oj, 13:05) "Restore the normal waging". PosedCowSprite and the Mill stand as they did before
12:40: the tail hangs from its root and swishes its tip 6 units either way, drawn with the far legs
behind the body, at k_cowSwishes, 15 a cycle, so a wag takes 2.7 seconds. tailSwing's comment reads
"-0.25 to 0.25" again.

**The sun and the moon as the Chase draws them** (Oj, 07:37, "Remove the sun corona and changing
into a crescent shape. Draw the celestials with the same code and closer glow the chase uses. Though
the moon may borrow some craters of ghost"). The Mill drew 16 rays turning round its sun, a disc 35
units in radius outlined in sunStroke that closed into a crescent as hasStars rose, and the sky's
PointGlow 166 units wide at sunGlow's own opacity. The Chase drew a disc 24 units in radius in
sunDisk, an OuterGlow rim of it 18 units wide at 0.75, and a glow 130 units wide at sunGlow taken to
0.65. That is CelestialSprite's drawCelestial now, and both scenes call it; the Mill's sun stands
where it stood, at (0.3, 0.15) of the frame, in the kept sky. By night the disc is the moon and
shows the Ghost scene's three craters at its size, 24 over 46, a fifth of the way to black from the
disc at the Ghost's opacities times hasStars, so the Chase's moon shows them too. drawSunCorona and
m_sunRadius are gone; sunStroke, sunCorona1 and sunCorona2 are drawn by no scene. The Chase's frames
by day are the same to the byte, Clear Day, Golden Hour, Summer Sunset and High Noon checked; by
night only the moon's disc differs.

Then (Oj, 07:49) "but keep the outer glow shape", and (07:50) "or use the same ellipse in chase
too": the Mill's glow lay twice as wide as it was tall, a PointGlow of xRatio 0.5. drawCelestial's
glow is that ellipse, k_glowWidening 2, 130 units high and 260 wide about the disc, in both scenes;
the Chase's glow, round until now, widens along the horizon with it.

Then (Oj, 07:54) "Lover the sun to the glow touch the mountain tops": the glow, 130 units high,
fades to nothing at its edge, so its edge meets the tallest peak under it, the far range's at 0.38
of the width reaching up to 0.39 of the height, with the sun at 0.19 of the height, where nothing of
it shows on the peaks yet. A sheet of the sun at 0.19, 0.22 and 0.25: Oj took 0.25, where the glow
seen meets the peaks, clearest at night. The sun stands at (0.3, 0.25) of the frame.

Then (Oj, 07:59) "As I see the glow is drawn behind the scene. That is not how it was before - that
glow should lit everything it reaches": the glow lay in the kept sky, behind the land. Laid over
everything last, it covered the sun's disc as well and drew it toward sunGlow at 0.65 - Summer
Sunset's sun went peach, Cyberpunk's pink - and src-over can't undo that; the clouds and the birds
pass in front of the disc, so the disc can't be drawn over the glow either. CelestialSprite splits
the glow out, drawCelestialGlow beside drawCelestial; the Chase calls both, glow first, as it did,
and stays the same to the byte. The Mill keeps the glow and the disc in the kept sky, lays the glow
again last over landOutline, all below the higher of the two ridges, so the mountains it reaches are
lit as the sky behind them is, and lights each cloud by celestialGlowAt its middle, the cloud's
color drawn toward sunGlow by that share. A cloud clipped to its own outline and lit by the glow
over it left its soft rim unlit, a dark edge in Cyberpunk. The ridge shows no seam. drawCloud takes
its place and its color; cloudOutline holds the shape. A frame at 1920 x 1080 costs the same within
the container's noise, perhaps half a millisecond more.

Then (Oj, 08:15) "Return the previous predator shape - I can not unsee a pig in the new one. Keep
eyes glow": the wolf is PeekingWolfSprite again, the old Mill's - a snout of five corners, an ear
out to each side and a hind leg - at its old size, 0.84 of a unit at the fir's distance as the gator
is. Its pose takes eyesOpen and earTurn from the scene in place of its own sin(cycleTime * 12) and
sin(cycleTime * 50), so the Mill's blink, 10.5 to 14.5 s of every 20, and its ear flick, 0.2 of a
turn for the first 0.5 s of every 5, run on as they did, and neither jumps when the cycle wraps; it
still breathes twice a cycle. Each eye has the glow the new head's had, drawGlow 6.5 units about the
middle of its triangle at 0.55 of the eye color. headOut moves the head, ears and eyes left of the
hind leg, so the head slides out from behind the fir, 45 units at the fir's distance, while the leg
shows past the fir's right side all along. Tucked in, the head stands 52.5 units above the fir's
foot behind its two lowest tiers, every corner of it covered. WolfHeadSprite is drawn by no scene.

Then (Oj, 08:33) "reduce the horizontal movement so he doesn't look like a cheshire cat from the
wonderland, make a part of him be always visible, hide the hind limb end behind the fir": the head
slid 45 units, from wholly hidden to wholly out, and the leg's paw stuck out past the fir's right
side between its tiers. The head slides k_wolfSlideReach, 18 units at the fir's distance, from 24 to
42 units left of the fir's foot, so tucked in it still shows its left ear and eye past the two
lowest tiers. PeekingWolfPose places the hind leg by hip, where it starts, in place of headOut; the
Mill keeps it 8 units left of the fir's foot and 54 up, where it reaches no further than the fir's
lowest tier covers, 25 units right and 16 down.

Then (Oj, 08:44) "he is supposed to peek from under the crown - make him smaller, the fir bigger and
put him there", and to the sheet of three sizes (08:53, with a shot of the old Mill, the wolf's head
under the old fir's lowest tier and his raised ear beside its slope) "his raised ear should be out
from the leaves". The spruce's lowest tier hangs 18 units above its foot, its drooping points 12, so
under it there was room for a head about a third of the old one, and the raised ear went into the
needles. drawSpruce takes crownRise, units its tiers stand higher on a longer trunk, 0 by default,
and StandingTree carries it. The wolf's fir is 1.25 where it was 1.05, its crown 6 units higher, its
lowest branches 24 units above the foot. The wolf is k_wolfSize, 0.7 of a unit at the fir's distance
where he was 0.84: the top of his head stands a unit below the lowest branches, his chin 2 units
over the ground, and his head slides 8 of the fir's units, from 26 to 34 left of the trunk, where
the ear he raises, 20 of his units above his head and 23 to the left, stands outside the lowest
tier's slope. His hip is 5 fir units left of the trunk and 25 above the lowest branches, inside the
needles. The gator stays where it was.

Then (Oj, 09:05) "a smaller fir, a lower head - so part of the neck tells where his body is (above
the head, behind the crown), part of the hind leg visible on the other side and the old swaying":
the wolf's fir is 1.0, smaller than the first 1.05, its crown 20 units up on its trunk, and the wolf
0.65 of a unit, so his head hangs 12 of the fir's units below the branches above it. PeekingWolfPose
carries shoulders, and the sprite draws a neck 11 of his units wide from the top of his head up to
them before his ears and snout; the Mill puts them 20 fir units left of the trunk and 52 up, behind
the needles, so the neck shows rising from his head into the crown. His head stands 34 fir units
left of the trunk, its top 25.5 up, so the ear he raises clears the lowest tier's end. His hip is 4
fir units right of the trunk and 35 up, behind it, and his leg reaches down past its right side
under the crown. The head no longer slides out: k_wolfLooksOut, k_wolfSlide, k_wolfSlideReach and
wolfOutAt are gone, and he keeps the old sprite's sway, his head, ears and leg rising and falling
twice a cycle. He blinks and flicks his ear as before.

Then (Oj, 09:25) "drop that tiny itsy neck and look at this", with the old Mill and a circle between
the head and the trunk, under the crown, on "the area that perceives as his neck and gives a hint to
where his body is": the top of his head is always hidden, the ear is out, the joint of ear and head
is behind the leaves, and the trunk is short, so his chin can go below its foot and he creeps in the
tree's shadow, his glowing eyes and twitching ear giving him away. The neck, PeekingWolfPose
shoulders and crownRise are gone, and the wolf's fir is a plain spruce at 1.0. The wolf is 0.8 of a
unit again, his size against a fir this big in the old picture; at 0.65 his right ear stays behind
the droop of the lowest tier between his head and the trunk. His head stands 23 fir units left of
the trunk and 17.5 up, so the top of it is behind that tier at both ends of his breath, his chin is
8.5 units below the foot, in the fir's shadow, and his right ear shows under the tier toward the
trunk, where Oj circled. His left ear rests 0.06 of a turn up (k_wolfEarLift), so it sticks out past
the tier's end instead of lying along its lower edge, with its root behind the needles; the flick
takes it up through their slope. His hip is 4 fir units right of the trunk and 16 up, behind it, and
his leg shows right of the trunk under the crown.

To watch: his breath moves him 3 pixels either way at any size, 1.4 fir units at 3840 by 1975, and
the margins above are set for that. In a window half as wide the same 3 pixels are twice the units,
and the top corner of his head and the root of his ear can show under the tier as he breathes.

Then (Oj, 09:54) "Only the shadow edge crosses his face", and on the options for putting him in the
fir's shade: "That's one time figure, that's designed to be used in only one place - under the fir.
There's no need to shadow him in code - the colors can be adjusted right in the theme fields". The
fir's shadow goes under the predator now. SpruceSprite exports drawSpruceShadow, which drawSpruce
calls first and which draws nothing for a clear color; the Mill lays the wolf's fir's shadow with
drawFirShadow before the gator and the wolf, and draws the fir over it with castsShadow false. Every
theme's wolfBody and wolfEar are what that shadow (chase.shadow) made of them, blended as
Color::blend does, so all of him looks as the part inside the shadow looked, and his eyes keep their
light. Vintage Noir's ear and Neon Jungle's body come out the same. The gator in Sahara Heat wears
wolfBody too and lies on the same shadow. The Chase came out the same to the byte in three themes.

Then (Oj, 2026-11-16) "Remove the peeking wolf's ear color - it has one coat color". SceneTheme
carries no wolfEar and PeekingWolfColors no ear: both ears are drawn in wolfBody.

Then (Oj, 2026-11-16) "Can you extend the river up to the mountains, with a left turn?" Of three
courses Oj picked B: k_upstream climbs from 0.39 / 0.572 up the far hills' dip to a bend at 0.414
and hooks left to 0.393 / 0.5472, on the hills' crest under the mountains. The bend pinches:
streamEdges sets each edge point square to the chord between its neighbors, and at a bend tighter
than the river is wide the inner edge's points cross into a sharp corner while the outer edge rounds
wide. Widening the upper reach, then the bend alone, kept the pinch; a round bend of five points on
a 9-pixel arc evened it out. Oj (14:15) "Keep B. Mask the sharp protrusion with cat tails and tall
grass", then (14:24) "More to left, don't clog the water".

drawBendReedBed stands 34 blades and three cattails on the land inside the bend, over that land's
sharp tip, hazed for their distance and 1.25 times the size things are there. It sways, and is drawn
each frame after the shore cattails: in m_land the reflections laid over the river each frame would
cover the blades and heads that stand over the water. Its spread is in shares of the frame's width,
as the river's is, so it keeps to that land at 2560 by 1080 and 1280 by 1024 as well.

Then (Oj, 14:38) four marks for swamp patches on a 3840 by 1975 frame: each end of the bridge and
either bank of the reach above it. The bend's bed is one of five in k_reedBeds, drawn by
drawReedBeds; a bed's seed sets its blades and its sway apart, and every other bed has its cattails
flipped. The two at the bridge are 0.55 of the size at their distance, a little under the pond's
shore cattails at 0.7. Then (14:44) "The placement's right, lack of reflections is not":
drawMovingReflections draws the beds mirrored about their lowest roots, as it does the shore
cattails about their feet. The reflection is cut to the water, so the near bank's bed shows none,
and the bridge's beds showed strips at the water's edges. Then (14:51) the bridge's right bed moved
from 0.3227 to 0.3148 of the width, still over the bridge's end, its left side at the water's edge
and its reflection under the bridge.

Then (Oj, 15:02) "remove the water trough field, take the calculated sprinkles color". MillTheme has
no troughWater and TimberMillColors no water: the trough pours foam at 0.81 of its opacity, the
drops' at the top of their run down the wheel, both through k_waterOpacity in drawTimberMillWater,
where it poured troughWater at 0.8. Only the pour's pixels change, in all 24 themes. colorsNum() is
161: 54 at the root, 8 in MillTheme, 99 in ChaseTheme.

Then (Oj, 15:18) "High Noon: Make the river darker and murkier": from a sheet of three steps, each
darker, duller and turned further from sky blue toward teal, Oj took the first, A. riverTop is
208EA8 over riverBottom 055F89, where they were 00BFFF over 1E90FF: Oklab L 0.60 and 0.46 where they
stood at 0.76 and 0.65, chroma 0.10 where it was 0.15 and 0.19.

Then (Oj, 15:24) "Summer sunset: make the river darker": from a sheet of three steps in Oklab L
alone, 0.10, 0.18 and 0.27, with hue and chroma kept, Oj took the middle one, B. riverTop is 617589
over riverBottom 4A5B6B, where they were 96ABC1 over 7D8FA1: L 0.55 and 0.46 where they stood at
0.73 and 0.64.

Then (Oj, 15:29) "Paper sketch: make the river darker": from the same three steps, 0.10, 0.18 and
0.27 in Oklab L with hue and chroma kept, Oj took B. riverTop is 53636C over riverBottom 41505A,
where they were 8798A2 over 73848E: L 0.49 and 0.42 where they stood at 0.67 and 0.60. The sun's
glow still shows on the water.

Then (Oj, 15:34) "Golden hour: mock darker and or matching the sky variations": a sheet of its blue
darker, the sky's amber, the amber darker, amber far over deep blue near, and a dark slate the sky
tints; then the slate at five lightnesses, and four steps from the river as it is to the lightest
slate, 77889B over 4B596C. Oj (15:46) "Keep it": Golden Hour's river stays 508CB4 over 326482.

Then (15:46) "Twilight: make the river darker": from three steps in Oklab L alone, 0.07, 0.13 and
0.19, smaller than the day themes' as the river was already dark, Oj took A. riverTop is 344677 over
riverBottom 172546, where they were 465A8C over 28375A: L 0.40 and 0.27 where they stood at 0.47 and
0.34.

Then (15:50) "warm orange fall: make the river darker": from three steps in Oklab L alone, 0.10,
0.18 and 0.27, Oj took B. riverTop is 697D88 over riverBottom 2E424D, where they were 9FB4C0 over
5F7480: L 0.58 and 0.37 where they stood at 0.76 and 0.55.

Then (15:54) "Cherry blossom: make the river lighter". Its riverTop, a navy 002166, stood far below
its riverBottom, a steel blue 4682B4, so the three steps lifted the top more than the bottom in
Oklab L - 0.10 and 0.06, 0.18 and 0.10, 0.27 and 0.14 - with hue and chroma kept. Oj took B:
riverTop 2E559E over riverBottom 64A1D5, L 0.46 and 0.69 where they stood at 0.28 and 0.59.

Then (15:56) "B, mock sun colors": a sheet of its gold sun, FFD700 in a white glow, as a butter
yellow, a blossom pink, a peach and a white disc in a gold glow; then the butter disc, and then the
gold one, each in three yellower glows, FFF8D2, FFF8BE and FFF8A9. Oj (16:05) "Keep it": the sun
stays as it was.

Then (16:05) "Magic Forest: Darker river": from three steps in Oklab L alone, 0.10, 0.18 and 0.27,
Oj took A. riverTop is 6885BA over riverBottom 4868A3, where they were 86A4DB over 6486C3: L 0.62
and 0.52 where they stood at 0.72 and 0.62.

Then (16:08) "Magic forest: whiter sails": from three steps lighter and less tinted, kept faintly
lilac with the sky - AEAECA, CBCBE1 and E6E6F4 - Oj took B. wingFabric is CBCBE1, where it was
7E7DA0: Oklab L 0.85 and chroma 0.03 where it stood at 0.60 and 0.05.

Then (16:11) "Arctic Dawn: darker river": from three steps in Oklab L alone, 0.10, 0.18 and 0.27, Oj
took A. riverTop is 8EB8C5 over riverBottom 8A8A8A, where they were ADD8E6 over A9A9A9: L 0.76 and
0.63 where they stood at 0.86 and 0.73.

Then (16:13) "less vivid pines". The firs wear treeLeavesBase and crownLight, which the round trees,
the far hills' trees, the lily pad and the Chase's trees wear too, with crownMiddle. From the three
taken to 70%, a half and a third of their Oklab chroma, and a fourth darker at 55%, Oj (16:15) took
C, a third: treeLeavesBase 9FBFB2, crownLight B9DACE and crownMiddle A8C9B9, where they were 66CDAA,
7FE9C8 and 6FD8AB, at the same lightness and hue.

Then (16:15) "mock suns": a calm peach, a pale gold, a rose dawn in a pink-white glow and an ice
white in a cool glow. Oj (16:19) took B: sunDisk FCE5BB, the pale gold, where it was a salmon
FFA07A; sunGlow stays FFFFFA. sunDisk also lights the stars, the lightning and the mill's spokes.

Then (16:19) "mock the house": its own colors calmed, weathered pale wood under a slate roof, a
Nordic red under a snowy one, and a whitewash under a dark slate. Its roof stood lit side dark,
roofTop 808080 under roofBottom C0C0C0, so the tile rows vanished, as High Noon's and Cherry
Blossom's had; every option had it lit on the right. Oj (16:35) "4", read as D, the whitewash, which
went in; then (16:37) "4 is C": he counts a sheet's rows with the colors as they stand first, so
his 4 is C, the Nordic red. bodyTop 9A4C40 over bodyBottom 70362D, roofTop E4EAEE over roofBottom
ACB6BE and timber D4D9DC, a pale trim that the window and door frames and the wings' stocks and hub
wear too, where they were 8B4513 over 696969, 808080 over C0C0C0 and 674528. The comments on those
lines and on sunDisk, which named the old colors, are gone.

Then (16:35) "mock the sails", shown on the whitewash and again on the red: its blue calmed, a white
canvas, a pale slate after the roof, and Clear Day's cream canvas at 0xCC. Oj (16:40) took C, the
slate: wingFabric B9C6D0, where it was a powder blue B0E0E6, and the line's comment with it.

Then (16:41) "twilight: mock the house and the bridge": its plum calmed, a dusk slate and a
weathered gray wood, the bridge in the mill's timber in each. Oj (16:48) took A, the plum calmed:
bodyTop 695361 over bodyBottom 43323D, roofTop 432D40 over roofBottom 2A1828, and timber and bough
5B403B, where they were 664A5C over 3E2B38, 492440 over 2A1125 and 6C4134. bough also draws the
Chase's signpost.

Then (16:52) "Clear day: mock rivers": its murky teal one and two steps lighter, a clearer blue
halfway to the first river, a green pond, and the first river, 46B4DC over 286DA0. Oj (16:55) took
5, the green pond: riverTop 2B7068 over riverBottom 023538, where they were 0E5257 over 011920 -
Oklab L 0.50 and 0.30 at hues 185 and 200, where they stood at 0.40 and 0.20 at 203 and 219.

Then (16:59) "where the peeking wolf's light make him dark": wolfBody stood light in Arctic Dawn
9F9F8F, Cyberpunk Night 00B8C1 and Underwater Realm 2EA1A4, and at a mid gray in Lunar Eclipse
494949. Oj (17:05) "cyberpunk leave him be; underwater, arctic dawn and eclipse: make him surface
color just a step darker than the fir shadow". The ground under the wolf's fir, as its shadow
darkens it, measured from renders: B6B4A5, 0A6979 and 363636. From one and two steps of 0.05 Oklab L
below it, Oj (17:07) took one in each: wolfBody A6A496 in Arctic Dawn, 005B6A in Underwater Realm
and 292929 in Lunar Eclipse. Arctic Dawn's shadow lies on pale snow, so its wolf came out a shade
lighter than he stood.

Then (17:08) "Arctic Dawn 3": two steps below its shadow, wolfBody 979587, a shade darker than he
stood at 9F9F8F.

Then (Oj, 17:14) "baby ducks sway right and left - increase range, make them also vary distance from
each other (accelerate and slow), especially the last one". A duckling sways k_ducklingSway, 2.4
units either way across its course, where every duck swayed 0.67, which the mother keeps as
k_motherSway. k_duckPlaces gives each duck its place behind the mother and a drift about it, a sine
of its own pace and phase: 5, 7 and 14 of her units either way, at 0.85, 0.65 and 0.5 radians a
second of the story. The last duckling's place went from 112 to 130 behind and the middle one's from
80 to 84, so at their closest the gaps keep 26 and 25 units, about a duckling's length; the last
one's gap runs out to 66. A drift is never faster than 7 of her units a second, and the family swims
25 in a 16:9 frame and at least 14 in a frame of any shape, so no duckling swims backward. Oj saw 20
seconds of the crossing as an animation (17:18, "this is right").

Then (17:22) "make their trails distort like other reflections". drawDuckWake draws a wake a pixel
row at a time, clipped to the row and moved by rippleShiftAt there, as the sun's glitter is, so the
lines break with the reflections around them at their own color and strength. drawDucks takes the
frame's Ripples for it. That is 10 to 20 clipped strokes a duck each frame: nothing to speak of on
the CPU backend, and not measured under Direct2D, where each is an axis-aligned clip. Oj saw it
animated (17:25, "this is right").

Then (17:30) "Make rain droplets more translucent". Of drops at half, 35%, a quarter and 18% of the
color's alpha times the rain's opacity, in Stormy Night and Toxic Waste, the two themes with rain,
Oj (17:32) took a quarter: drawRain fills them at rain.opacity * 0.25, where it was 0.5. The Chase's
rain is the same drops.

Then (17:38) "Make the dust flow more chaotic". Every streak drifted the same three widths a cycle
on a level line. drawBlowingDust gives each mote a whole number of widths a cycle, two to five, a
gust that pushes it on and holds it back along its way, 10 to 40 units at 4 to 10 turns a cycle, and
an eddy that lifts and drops it, 4 to 18 units at 5 to 14 turns; whole turns keep the cycle closed.
A gust is held to k_gustHold, 0.8 of the mote's own drift, so no mote turns back. Each streak lies
along the way its mote moves, from 0.4 to 2 times its 2.5 units as the mote goes slower or faster
than its drift. That cut was first only mocked up; Oj (17:43, 17:44) "There's no change", "No change
in the tree", and a stronger one went in - gusts of 20 to 60 units at 8 to 20 turns, eddies of 12 to
42 at 15 to 40, one to five widths - then (17:47) "Less chaotic", one between, and (17:49) "The
first version seems all right, but that was not in the tree": the first stands. Sahara Heat, Desert
Dusk, Steampunk Adventure and Vintage Noir blow dust, in both scenes.

Then (17:56) "dust effect uses 3 colors: from the very dark (the current one) to the very light".
A middle tone halfway in Oklab between effectColor1 and a light end was mocked, with the light end
in cream, near white or sand. It would have needed an effectColor3, which shifts every color after
it, and Oj (18:03) dropped it: "no middle tone then - only dark and light". Of the light ends again
and effectColor2 as it was, Oj (18:07) took near white in all three - Oklab L 0.97 at 8% of the
dust's chroma, in its hue: Sahara Heat F9F4F0, Steampunk Adventure F9F4F2, Vintage Noir F5F5F5.
effectColor2 holds it, which none of the three drew anything with; Steampunk Adventure's comment on
it, steam puffs, went. BlowingDust takes color1 and color2 as FallingLeaves does, every other streak
in each, and drawWeather hands it the theme's two effect colors, so the Chase's dust is the same.
Desert Dusk's two are one gold, and its dust stays one color.

Then (18:48) "Let's try randomize color from 1 to 2". Each streak at a random point between the two
was shown, blended straight or in even steps of Oklab lightness; Oj (19:00) "A". drawBlowingDust
gives a streak colorBetween(color1, color2) at pseudoRandom(i, seed + 9), so an effect reads 9 past
its own seed, and the layer seed steps, 10 in both scenes, still keep the layers apart.

Then (Oj, 2026-11-17 03:21) "the ducks cruise, the birds crossing the sky, and the cow going to
drink all happens at the same time". The ducks swam from 4 to 60 s of the story, the birds flew from
22 to 48, and the cow was away at the water from 16 to 54, so all three were under way from 22 to
48. End to end they take 120 s of the story's 80. Shown on a timeline: the same speeds with the cow
first and the birds over the ducks, a story of three cycles with one at a time, or the ducks a third
quicker; Oj (03:31) "A". The cow sets off at 0 - its head up by 2, at the water by 10, drinking from
12 to 24, back from 27 to 35 and grazing from 38 - and looks up from 48 to 53 as the birds come
over. The ducks swim from 40 on past the story's end to 16, k_ducksSwim 40 to 96, and the birds fly
from 46 to 72. ducksAt times the ducks' drift, sway and paddling from when they set off, since the
story wraps under them; the ducklings keep their least gaps of 41, 26 and 25 units. The fish still
jump at 14 and 58. The last two ducklings are still at the frame's right edge when the cruise ends,
and go from sight there, as they did at 60.

To watch: the gator and the cow move with `sin(t * 15)` and `sin(t * 30)`, which are not whole turns
of a 0 to 1 cycle, so they jump when the cycle wraps. The water lily bobs one and a half times a
cycle, and jumps the same way.

**The mill's figures and weather are sprites and effects** like the other scenes' (Oj,
2026-11-07, "Pull them out too"): the cow, the trees, the mill, its wheel, the reeds, the lily, the
wolf and the gator, the rain, the lightning, the snow, the leaves, the fireflies and the dust.
What stayed is the scenery drawn once - the sky and hills cached in a bitmap, the sun's corona, the
clouds, the river, its foam, its reflection and its fog - still drawn through the canvas with the
offset, as before. `faded` and `calculateSyncRotation` went to the kit, and `pseudoRand` gave way to
pseudoRandom, which is the same sum.

**The theme moved out to ThemeBlend** (Oj, 2026-11-10: "I can easily see how Chase and Mill can
share themes", then "1. shared" and "go"). The pick, the crossfade and animationTick went into
ThemeBlend for ChaseScene to use as well, readoutColors into readoutColorsOf, and the weather block
into drawWeather. The background bitmap is redrawn when wornVersion() moves. Renders of Fresh
Spring, Calm Night, Winter Frost, Golden Hour and Cyberpunk Night came out the same to the bit
before and after.

The crossfade's step reads its target from a member, m_crossFadeTarget, as MillScene's did through
m_nextTheme. AnimationController::start leaves an animation already heading to the same end value
alone, with the step it had, so a step that captured its target would go on toward the first of two
quick picks. A first cut captured it, and the renders differed.

The mill draws its fireflies just before drawWeather, where they came between the snow and the
leaves. No theme has fireflies beside other weather, so only a crossfade between a theme with
fireflies and one with rain or snow draws them in another order.

**The cow's tuft gives under her muzzle** (Oj, 2026-11-17, "the cow's munching the grass and the
grass won't even move"). It stood unbent through the whole story: drawGrassPatch took 0.0 for its
lean since the tuft went in, so the Chase's blades bent under the wolf and the Mill's under nothing.
Her jaw drives it now. As she shuts it on a bite the tips swing k_cowTuftPull, 0.4 radians, toward
her muzzle, and as it opens they spring back to k_cowTuftHeld, 0.35 of the full pull. The lean is
read from her pose and not from the story, so the blades cannot disagree with her: it needs her head
past 0.9 radians of drop, and her standing within k_cowTuftReach, 60 of her units, of where she
grazes. That leaves the tuft still while she walks, and while she drinks with her head down at the
water, and it eases in as she lowers her head at 36.

## CowColors

Oj, 2026-11-07: "at night its horns illegible", then, picking light horns at night from renders
of three ways, "limbs are suffer too". By the theme colors, the horns and the tail stood as low
as 1.0:1 against the night skies and the legs as low as 1.1:1 against the hills. In the 13 themes
where they turn light, they now stand at 3.5 to 13:1.

**The rule compares two contrasts rather than reading how dark the backdrop is.** The renders Oj
picked from turned the limbs light below a sky luminance; carried to every limb, that made
Twilight's legs and Vintage Noir's horns worse, 2.4 to 1.2 and 2.5 to 1.1, where the backdrop is
middling. Comparing the contrast of either color never makes a limb worse, and the night themes
come out as in those renders. Where neither stands out the limbs stay as they were: Lunar Eclipse,
whose body and detail are one gray, and the legs in Underwater Realm and Cyberpunk Night.

The backdrops are read off the theme in MillScene::draw: the sky's gradient at 0.58 of the height,
and the front hill's at 0.38 of its own, darkened by a tenth as drawHills does.

Then (Oj, 2026-11-10, 21:23, on a screenshot of Winter Frost) "Make the left hill lighter and the
winter cow white". The front hill was the back hill with its Hsl luminosity scaled by 0.9. Hsl is
Okhsl, whose saturation is relative to the gamut at that lightness, so scaling the lightness of a
near white keeps a high saturation and the chroma grows as the gamut widens: Winter Frost's F0F5FF
hill came out a light blue, L 0.80 and chroma 0.054 against the back hill's 0.90 and 0.027.
Three rules were rendered in six themes: the luminosity scaled by 0.95, a tenth of the way to
black, and a twentieth of the way to black. Oj took the twentieth (21:30), so frontHillColor is
colorBetween(color, black, 0.05) in drawHills and in the cow's groundBehind alike; Winter Frost's
front hill is now C3D0E1, L 0.85 and chroma 0.028. In the same message, "and the white cow on
golden hour": mill_fix had darkened both cows to stand 0.15 from the sky and hills (Winter Frost's
by 0.28 to A4A4A4, Golden Hour's by 0.235 to B2A9A0), and the generator's theme_edits.py now
restores their own colors after it: FFFFFF with C8C8DC spots, and FFF5EB with 5A3C28 spots.

## StarField

Mill's four-point stars moved into the shared field on 2026-11-07. Comet and Earth adopted the
same stars, then Ghost and Orrery followed when the dot renderer was retired. The stars are
filled individually so overlapping stars blend together.

## ChaseTheme

The grass is two fields, each named for what it is (Oj, 2026-11-16: "It's all grass, so grassTuft,
grassBlade, grassPatch are better names"). grassBlade holds the light and the dark shade of grass
blades and tufts. A tuft always matches one of the blades, so it has no field of its own, and the
blades are not tied to the near bank - "nobody bans you from using the same blades anywhere".

grassPatch holds the three shades of the patch on the Chase's trail. It is an obstacle lying on the
path and well lit even at night, a highlighted patch rather than a regular one, and it suits the
Mill cow's tuft too. The Mill's meadow tufts wore two of its shades, which Oj called a wrong move;
they wear the blades' shades, one tuft in three the dark, as one near-bank blade in three does.

Then (Oj, 12:43) "remove dead fields and move the shared fields under the root". SceneTheme drops
the nine fields no scene read - sunStroke, sunCorona1, sunCorona2, riverReflect, lilyPad, lilyFlower
and its own reedStem, reedHead and shadow - and takes from ChaseTheme every field the Mill draws
with, each beside its kin: the mountains by the hills, the crowns and the bark by the leaves, the
grass, the reeds, the stones and the shadow together, the flowers' heart by the petals, the
butterfly's wings after them, and the duck colors after the mother duck. duckBeakShade, which only
the rubber duck wears, came along so the duck's colors stay together. The Chase's helpers that draw
with them take the SceneTheme and keep a `chase` reference for the Chase's own colors.

Then (Oj, 13:30) "drop the night swap": by night the Mill's meadow tufts turned into the meadow's
own color a shade darker, which left them dim marks where the Chase's lawn tufts shine. They keep
the blades' shades by night too, hazed and faded by depth band, and each theme's grass is already
set to show on its own meadow.

## The Chase's backdrop

Oj (2026-11-17, 12:36): "The Chase's backdrops are either too empty and boring or repetitive and
boring". The scene had two clouds and four trees to a tile, the tile fitted to the cycle's travel,
so the same two and the same four came round every 18 to 25 seconds; the sky above the mountains and
the meadow below them stood bare. More of the same shapes would have clone-stamped them faster, so
the change went the other way: more kinds, fewer copies, and a longer road before any of it returns.

**Everything now scrolls by the journey.** forEachTile takes the journey - the camera's whole travel
- rather than the cycle's travel, so no layer jumps when the cycle comes round. A period that the
cycle's travel divides still brings a layer round with the cycle, so the ground, the grass and the
weather are unchanged, and the mountain ranges already went by the journey. The sky, the pale hills
and the hillside cover take strips longer than any frame and than a cycle's travel, so a frame never
shows two copies of one and none of them comes round within a cycle.

**The sky keeps three depths** (drawClouds). High wisps at 0.018 of the camera's speed over a
4300-unit strip; ten heaps of cloud at 0.045 over 3400; and a low bank of small cloud at 0.03 over
3600, which the mountain peaks stand in front of and which fills the bare band between the heaps and
the mountains. A cloud's outline is three to five lobes, each with a share of the width and a peak
of its own, and the valley between two of them stays above the base: the first attempt's equal
scallops read as combs. A cloud takes 50 to 100 per cent of the theme's cloud color, a wisp 30,
and a low cloud 35 to 65.

**Each bank drifts on its own clock too** (Oj: "the clouds could receive their own drift too"), the
farther slower: 1.5 units a second for the wisps, 2.5 for the low bank, 4 for the heaps, each
wrapped at its own strip, and each cloud bobs a unit or two as it goes. With the camera stopped at a
beat the sky still moves, as the flocks do.

**The loop's ends did not meet** (Oj: "The clouds loop ends don't meet"). The drift was counted from
the cycle's fraction, so at the story's end the clouds and the flocks ran back to where they had
stood at its start - a jump of sixty seconds of drift. The sky's clock is now the scene's seconds
counted across cycles: cyclesPassed times k_cycle plus the fraction, so clouds and flocks cross the
loop's end as they cross any other second. Their own wraps at the strips are invisible, because a
strip repeats exactly.

**The birds** (drawSkyFlocks) are the Mill's flock color brought over: three flocks to a 5600-unit
strip at 0.08 of the camera's speed, each three to five birds, each a pair of short strokes a
shallow V apart.

**The birds were stiff**, and Oj: "You would have get away with completely immovable flocks of stiff
birds if the camera had not stopped every now and then". The camera holds still at the story's
beats, so a bird frozen by the camera's stillness shows at once. The first pass gave each bird its
own beat and had the flock sway, bob and drift, and Oj: "Have you seen a birds flock? If not, you
can look at them in the Mill".

**The V was the wrong lesson.** A Mill-style formation was tried, five birds in a V with the beat
running down it, and Oj: "restore your flock dispositions: it more random and interesting. The only
wrong part is animations. They are not moving at all. Not yours, not these ones. '2.1-3.2 beats a
second' - that was never delivered". The loose group is back, each bird at a place of its own with a
swept pair of curve wings, and the formation went.

**The beats were a cycle's length too slow.** SceneTime::cycleTime is the cycle's 0 to 1, and it
was handed to the flock as seconds: nine radians over a whole cycle, a bird beating once a minute,
which is why neither the new flock nor anything else that read it moved. The beat and the flight now
take cycleTime times k_cycle's seconds, so the birds beat 2.1 to 3.2 times a second and the flock
flies at k_flockSpeed, wrapping at the strip's end. The camera's stops no longer freeze them.

**The pale ridge behind the meadow** (drawFoothills) is the second hill band, at 0.06. Three
attempts went before it: at 0.645 its crest stood above the meadow's across the whole frame and
read as a flat pale field; with 5200-unit waves it had no shape to read at all; the shape that
stands sits at 0.665 over a 1400-unit period, so it shows through the meadow's dips and hides
behind its crests.

**Its color is the theme's haze alone** (Oj, 2026-11-17). It stood at 0.11 with hillTop hazed and
then taken 0.3 of the way to skyBottom by hand, to part it from the meadow's hills; Oj: "That's
wrong move. Hazing is the haze's job, and if it seems small - move layers or adjust the air
thickness". The hand blend is gone; the ridge stands at 0.06 instead, far enough back that
hazed(hillTop) at its own distance parts it from the meadow's hills at 0.2 and from the near
mountain range at 0.05. Its woods stand on a strip of their own, 5200 units, so a crest's shape
and the wood on it never come round together.

**The far layer took some of the near one's cover** (Oj, 2026-11-17: "Make hedges scarcer. Instead
put some onto the second backdrop, along with some trees"). The meadow's hills keep two hedge runs
to their 6400-unit strip where they had five, and the pale ridge gained hedges and trees of its own,
each on a strip: ten hedges to a 5800-unit strip and five trees to a 4900-unit strip.

**The first far hedges were three long runs**, and Oj: "Segments length should be similar - on the
second backdrop there are hedges from horizon to horizon now and that's wrong, because they are the
same bushes". They are fourteen pieces now, all of a size, and the meadow's own stretches narrowed
to 140 to 260 to match. A piece is 42 to 78 units, three tenths of the meadow's length: the layer
stands at 0.06 where the meadow stands at 0.2, so a thing of the same real size shows at three
tenths of it (Oj: "the hedges should have an absolute similar length not projected one"). Their
color is the theme's leaves shaded toward hillBottom, both hazed at the layer's distance: foliage
is not land, so it does not wear the band's color. The far trees' trunks were in the wood too, and
Oj: "Tree trunks should be tree trunks color and not green"; they take the theme's bark, hazed with
the layer.

**The balls on the far crest are trees now** (Oj, 2026-11-17: "Put trees instead of green balls onto
the far hills"). Each of the sixteen is a tapered trunk in bark under one to three crowns of the
layer's foliage, the trunks gathered in one ScatteredShapes path and drawn before the crowns' path,
so no crown floats on a missing trunk. The crowns were mixed 0.45 of the way toward the ridge's own
color, which faded them into the land, and Oj: "the far tree crowns are faded more than the far
hedges"; both now wear the theme's leaves hazed at the layer's distance and shaded toward hillBottom
hazed the same - the crowns 0.3 of the way, the hedges 0.55. Nothing on the layer is mixed toward
the band.

**The hedges were tracing the hills' contours** (Oj: "The hedges follow the hills shapes too
closely, add some deviations", and then "the closer ones are glued to their hills contour"). A hedge
is planted, not poured along a contour. A far piece lies level or at a slight tilt of its own, at a
height drawn for it, so it parts from the crest wherever the crest rises. A meadow run is laid as
its own line too: a start height, a slow sway and a tilt, and only pushed down where the crest falls
into the line, kept 6 units below the crest and 12 above the trail. Both read as planted on the
slope rather than painted along the ground line.

**The hedges nearly vanished on most themes** (Oj: "check the hedges contrast on themes"). Measured
against the ground they stand on, the hedge color came out at 1.01 to 1.33 of contrast in 22 of the
24 themes - pastel, night and neon alike, where 1.0 is no contrast at all.

**Contrast was settled in clear air, once for the object** (Oj: "you don't measure contrast on
layers. You measure contrast and calculate a contrast color one time for objects and not for
layers, with clear air, and then allow haze to do its job"). The attempts before that measured the
rendered hedge against the hazed ground of each layer and pushed it until that number cleared a
floor - on the meadow's hills it worked, and on Lunar Eclipse it turned a far hedge near black on the
pale band.

**No formula gets it right on every theme** (Oj: "Now they're vanished on other themes. You can't get
them right on every theme with a simple formula"). Each round of it fixed one theme and broke
another: the black-and-white pole turned Lunar Eclipse's hedges to the hardest contrast a soft theme
had, and the gentler pole left other themes flat. A hedge has to read on a high-contrast picture and
vanish into a washed-out one, which no color derived from the hills can do. So the hedge is a theme
color now, `SceneTheme::hedge`, stated beside the rest in each of the 24 themes; the scenes only
haze it, at 0.2 for the meadow and 0.06 for the far pieces, and the far crowns stay the leaves
shaded 0.3 in clear air and hazed after. The measuring script and the floor went with the formula.

**The crowns of one clump first shared a ScatteredShapes path**, and since the fill was even-odd,

**The crowns of one clump first shared a ScatteredShapes path**, and since the fill was even-odd,
Direct2D cut a hole where two crowns overlapped - the CPU backend fills them apart and showed none
(Oj, 2026-11-17: "This one is rather a path painter gap than your fault. But this 'feature' may be
actually used in some icon to draw a hole"). The painter's rule is the path's and SVG's nonzero now
(see Scene draw above), so the crowns are back in one batch and the overlap joins. The even-odd
rule is still what a hole asks for where the inner figure runs the same way - the gear's rim and
the escape wheel.

**The meadow's hills carry several kinds of tree** (drawHillside): a round tree, a broadleaf, a
poplar, a fir, a coppice of three trees and a bush, 44 stands along a 6400-unit strip. A stand
lower on the slope stands nearer and draws larger. The first version put every tree on the crest at
one size, which is what made the old row of four read as a stamp.

**A coppice drew its trees one after another**, each with its trunk and then its crown, so the
right-hand tree's trunk lay across the middle tree's leaves (Oj, 2026-11-17: "That some tree
overthere", a crop of the clump). It now draws all three trunks before any crown, and the three
stand a little further apart, so no trunk stands in front of another tree's leaves.

**The hedges took the longest.** A band path along the slope read as an embankment; separate
ellipses read as a line of dots; larger ellipses that overlapped still read as beads. What stands is
one path per stretch, whose top is grown in humps and whose base is the ground it stands on, 12
units clear of the trail: two runs to the strip, 600 to 1300 units long, and a run comes apart in
stretches of 140 to 260 units with a gap of 70 to 150 units between them (Oj, 2026-11-17: "hedges
wanted, make more gaps", and later "Make hedges scarcer", and "Segments length should be similar").
The base does not trace the contour (Oj: "The hedges follow the hills shapes too closely, add some
deviations"): it wanders up to a dozen units either side of the ground line and drifts along the
run, so the hedge keeps its own line. The humps take their own widths and heights, and one in eight
is a taller clump, so the line does not read as a cord. Each end of a
stretch is capped with a half-oval over the flat cut, so the stretch closes on a rounded shoulder
instead of a dropped vertical wall. A first pass mixed the hedge only 0.25 of the way from the crown
to hillBottom, which left it all but the same value as the meadow: the rounded ends read and the
length vanished. It is mixed 0.55 of the
way now, and its humps stand 16 to 24 units up, so the whole stretch reads. They stand lower on the
slope than the trees and are drawn before them, so a crown hides a run where the two meet. A first
version drew them after the trees and higher up, and a run that climbed a crest then crossed two
crowns as a ribbon in the air (Oj: "what is this snake-like ribbon hanging in the middle of the air
across the tree crowns supposed to depict?").

**The sky's clouds and the far cover were read in the scene**, not in a mock: `MillScene.exe --scene
Chase --theme "Clear Day" --render ...` at 1920 and 3840 wide, and in Midnight, Paper Sketch and
Underwater Realm. Forty frames at 1920x1080 render in 2.07 s against the Mill's 3.04 s on the same
machine, the PNG encoding included in both.

**Refused: buildings.** The proposal that offered a far farm - a windmill, a farmhouse, a church
spire, sheep and fence lines - was turned down for the natural countryside alone, so the horizon
holds no roof.

## Render scale

**The setting, 2026-11-30.** Oj asked for resolution or upscaling settings in MillScene. The scene
draws at the panel's pixels today, so the only lever is the size it is drawn at. The chosen shape:
a framework setting - `ApplicationProperties::offersRenderScale`, the `RenderScale` node of the
`Performance` section, and `AppContext::renderScalePercent` - with the row in Settings' Graphics
backend section, and one Graphics backend group on the scene's context menu holding the backend
lines and, on the CPU, a Render scale caption with the same percentages. **The share is hidden on
the GPU** in both places, not disabled: the Settings row hides through the backend switch, and the
menu drops the caption and its lines when the GPU is picked from inside the open group, so the two
never stand over a backend that does not keep them. The shares grow 25, 33, 50, 75 and 100 percent;
a config naming anything else is brought to the nearest and written back. The Settings row's five
buttons share one fixed box and the Theme row's spacing, and the options page's height reserves
the row, so the save footer and the row fit together.

**The CPU backend is the one that offers it.** The scaled path is a persistent CPU canvas at
`panel * share`, repainted only over the dirty rect, then a CPU box upscale. The GPU's drawing is
the window's target, and the framework's GPU offscreen - `IBackend::cacheDrawing` - is a one-shot
cache of a completed drawing: enough for a static `SceneLayer`, not a persistent per-frame target
for an animated scene, and its upscale is Direct2D's linear sampling. A GPU share would need a
persistent D2D target and would pay a full 4K blit; on the reference UHD 630 the CPU backend is
faster, so the setting stays on the CPU. The row and the menu group are hidden while the GPU
backend draws. The framework holds the answer; MillScene's draw path does the work.

**How the frame is made.** `MillSceneForm::drawShownScene` keeps a `Graphics::Canvas` over a
`Graphics::Cpu::CpuBackend` at `panel pixels * share`. The scene draws into it at bounds
`{ 0, 0, renderWidth, renderHeight }` with an identity transform, so scenes that keep layers from
`SceneParams.bounds` - MillScene's sky and land, every `SceneLayer` - keep them at the smaller size.
The pixels are then laid over the panel with a box in `drawScaledPixels`: two source pixels per
panel pixel is an AVX2 block copy, and any other ratio a weighted area average of the source
pixels a panel pixel covers. Its rows spread over the cores. The panel's own paint clip becomes
the render canvas's dirty rect, so a partial repaint still redraws only what it covers; the rect
is grown a pixel for the sampling reach.

**The scene's own coordinates are the render size.** `ScenePanel` holds both the panel's bounds and
the render bounds, and converts the pointer, the drag and the let-go speed from one to the other.
Earth's globe turns by the same visual amount at 50% as at 100% because the pointer's 200 pixels
become 100 in the scene's frame. The readout's `pix` line and the chart's dimensions are the render
size, and the benchmark wraps the upscale with the scene's drawing, so `ms` is the whole frame's
scene work.

**The bilinear pass measured** on this machine, window 2140 x 1740, CPU backend, Clear Day, first
frames dropped:

| scene | share | pix | draw | FPS |
|---|---|---|---|---|
| Mill | 100% | 2100x1595 | 9.99 ms | 48 |
| Mill | 50% | 1050x798 | 6.65 ms | 64 |
| Earth | 50% | 1050x798 | 6.10 ms | 64 |

The 50% Mill was a third faster, not four times: the upscale was a full panel pass, and a good
part of the frame is work that is not per-pixel. Its CPU reading rose from 140 to 521 percent
because the upscale spreads over the cores, which the metrics tooltip now says. The picture was
visibly softer - the grass, the mill's edges and the cow - while the readout and the menus stayed
sharp. That pass is gone; see the box below.

**The box upscale, 2026-11-30.** The scalar bilinear pass was the cost at 4K, so it became a box:
a two-source-pixel-per-panel-pixel ratio is an AVX2 block copy, and any other ratio a weighted area
average. On the same 2140 x 1740 window (Mill, Clear Day): 100% 9.66 ms, 50% 4.86 ms, 33% 3.38 ms;
the 100% path is the native draw and did not change. The 50% picture is sharp, the 33% visibly
blockier at the mill's edges and the cow, and the readout and menus stay sharp. The CPU reading
fell from 521 to 254 percent at 50% and from 404 to 134 at 33%.

**A matched 100% A/B.** The 100% case was first read on the changed build only, so a clean worktree
at HEAD was built beside it and the two were alternated four times at 1600x895 (Mill, Clear Day,
CPU, `CLAFI_FPS_TRACE`, 12 samples a run after 4 warm-up seconds): before 4.64, 4.65, 4.68 and
4.66 ms of draw, after 4.65, 4.66, 4.69 and 4.67; frame 15.62 ms in every run, pix 1600x895 in every
run. The +0.01 ms median is inside the 0.04 ms run-to-run spread, so the native path carries no
measurable cost. The 9.99 ms at 2100x1595 above is a different window and run, not a before figure.

**Rejected.** Drawing the whole form at a lower resolution and scaling the window's frame would
blur every control's text for a scene that is the only expensive part. Keeping the panel's bounds
and scaling the canvas transform would leave MillScene's still layers at the panel's size, and its
`drawPixelViews` ignores the transform. A persistent GPU offscreen target, rather than the one-shot
`cacheDrawing` cache, is the missing piece for a GPU share; with the CPU faster on the reference
PC, the setting stays on the CPU.

**Fedora at 4K, the bilinear pass, 2026-11-30.** fedya's desktop was locked, so the app ran headless
in a private `kwin_wayland --virtual` output at 3840x2160; the scene panel was 3840x2106, the
Interface Scale 129, the scenes Mill and High Wire in the They camera (CameraSway Low, SplitView
false), the theme Neon Metropolis. The before binary was a clean HEAD worktree built beside the
change on the box. Draw and frame are medians of 18 to 29 one-second samples after six warm-up
seconds:

| scene | share | pix | draw | frame | FPS |
|---|---|---|---|---|---|
| Mill | 100 before | 3840x2106 | 30.6 | 47.6 | 21.0 |
| Mill | 100 after | 3840x2106 | 29.8 | 47.6-48.8 | ~21 |
| Mill | 75 | 2880x1580 | 36.8 | 54.1 | 18.5 |
| Mill | 50 | 1920x1053 | 26.2 | 43.0 | 23.3 |
| Mill | 33 | 1267x695 | 21.2 | 41.7 | 24.0 |
| High Wire | 100 before | 3840x2106 | 34.3 | 52.6 | 19.0 |
| High Wire | 100 after | 3840x2106 | 34.1 | 52.6 | 19.0 |
| High Wire | 75 | 2880x1580 | 39.3 | 57.1 | 17.5 |
| High Wire | 50 | 1920x1053 | 27.2 | 44.4 | 22.5 |
| High Wire | 33 | 1267x695 | 22.5 | 39.2 | 25.5 |

**The native path carries no cost on Fedora either**: Mill is 30.6 ms before against 29.8 after,
High Wire 34.3 against 34.1, and the frame times are the same. **With the bilinear pass, 75% was
slower than 100%** on both scenes: that pass was a nearly constant 19 ms at 4K - 36.8 less 0.56 of
30.6 is 19.6, 26.2 less 0.25 of 30.6 is 18.6, 21.2 less 0.11 of 30.6 is 17.8 - while the 75% scene
saves only 13 to 15 ms. At 50% and 33% the scene saving paid for the pass and the draw fell 13 to
34 percent, but the frame only 10 to 25 percent, and the CPU rose from 240-297 percent to 440-483.

**The box A/B at 4K.** The bilinear binary and the box binary ran back to back on the same virtual
output, one run each:

| scene | share | bilinear draw | box draw | bilinear frame | box frame |
|---|---|---|---|---|---|
| Mill | 100 | 30.93 | 30.39 | 47.62 | 47.62 |
| Mill | 75 | 34.86 | 27.04 | 55.56 | 44.44 |
| Mill | 50 | 26.28 | 12.49 | 43.48 | 28.99 |
| Mill | 33 | 21.64 | 12.14 | 38.46 | 28.57 |
| High Wire | 100 | 34.29 | 34.98 | 51.28 | 52.63 |
| High Wire | 75 | 38.83 | 28.94 | 57.14 | 46.51 |
| High Wire | 50 | 27.04 | 13.59 | 44.44 | 30.30 |
| High Wire | 33 | 23.20 | 13.21 | 40.00 | 29.85 |

**The box takes half the 50% draw** (26.28 to 12.49, 27.04 to 13.59) and 44 percent of the 33%
(21.64 to 12.14, 23.20 to 13.21); the frame rises from 21-26 to 33-35 FPS. **75% now wins**: 27.04
against 30.39 and 28.94 against 34.98, with the frame at 22.5 and 21.5 FPS against 18.0 and 17.5
with the bilinear pass. The CPU at the scaled shares falls from 417-489 to 179-347 percent. The
100% rows are the native draw and agree within the run spread.

**Next.** The 50% and 33% are the shares worth taking, and 75% now wins rather than losing. The
general box's column sums are still scalar; a SIMD pass there is the next lever, and a filter
choice (smooth against pixelated) would show what the box trades away.
