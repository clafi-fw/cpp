# Diagnostic

The author's side of the footnote of the same name.

## Options

The build selects the Diagnostic brick and sets the switch that Diagnostic::Options reads.
The window and FPS page need FpsChart and Grids. MillScene selects FpsChart directly for its
readout. The chart and benchmark import neither the diagnostic window nor the grid controls.

`Diagnostic.Log.Switch.cpp` belongs to the common units. The entry points reach the window
through `if constexpr (enabled)`. The configuration schema is available in both builds.
The window lives in a function-local static so its controls are constructed only after the
application context and element table exist.

The release settings override the diagnostic switch in both builds.

## createDiagnosticLogConfigSchema

The constructor selects no tab at all - which page the window opens on is the config's answer, and
restoreDiagnosticLogState is the first moment that answer exists.

The page is kept by its tab caption rather than by a number, so a page added between them moves
nothing. The captions are stated once and the tabs are built from them, so the name written and the
name matched cannot come apart.

## FpsPage

The drive is a repeater, which is a timer - the lowest priority message there is. A pointer
streaming moves, and the paints they cause, hold it off for as long as the pointer keeps moving, so
the whole frames are the idle thread's work.

A window that has gone is never reached, because the one pointer kept to it is compared and never
dereferenced - what the window grid says about it was copied while it was live.

**The numbers are text cells of moving columns** - see Grids::MovingText. Rewritten ten
times a second, they are shaped past the layout cache, which a text cell of an ordinary
column would cycle and empty for every other window.
