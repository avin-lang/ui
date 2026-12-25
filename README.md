# ui

User interfaces for Avin: syslui's views, controls, signals, dock and code editor, and syslui-sdl's window and frame
loop, bound for Avin; components and state written in Avin over them; and drawing and tapping a
tree with no window.

A program with a window reaches it through the **`ui` package**, which binds two Sysl packages:
**syslui**, which lays a tree of views out, paints it, measures its text and routes its events, and
**syslui-sdl**, which opens the window, runs the frame loop and turns the platform's events into
syslui's. The package is a thin binding: every view, control and signal in it is syslui's own,
reached through [handles](https://avinlang.dev/spec/sysl-bindings/#handles), and its functions are syslui's under Avin's
names. On it stands a layer written in Avin, [components and state](#components-and-state): an
interface built by functions from state the program keeps, and built again when the state changes.

The package's module is **`dev.avinlang.ui`**, written in Avin; the import binds `ui`. A program
depends on it in its `avin.hocon`:

```hocon
dependencies {
  ui { git = "github.com/avin-lang/ui", version = "0.0.12" }
}
```

or with `avin add github.com/avin-lang/ui@0.0.12`. ui 0.0.12 needs avin 0.0.83 or later. It names
`syslui-sdl` 0.3.3 in its own `sysl-dependencies`, which brings syslui 0.3.3 and SDL3, so a program
using it names no Sysl package itself, and is linked with SDL3.

```text
import dev.avinlang.ui.{View, app, button, column, invalidate, run, text}

var count = 0

add()
  count += 1
  invalidate()

screen() -> View = column([text(s"$count"), button("Add one", add)], 16)

main() -> int = run(app("Counter", screen)) match
  Ok(_) -> 0
  Err(_) -> 1
```

## Views

`View` is a handle on syslui's `View` trait: whatever view a binding answered, a leaf, a container
or a modifier wrapping another. Each modifier answers a new view wrapping its receiver, so a chain
reads from the innermost view out: `text("hi").padding(8).panel()` is a padded label on a surface.

| Function | View |
| --- | --- |
| `text(s)` | One run of text; Unicode is measured and drawn whole |
| `spacer()` | A gap taking one share of what its column or row has left over |
| `column(children, spacing = 0)`, `row(children, spacing = 0)` | Children top to bottom, or left to right, `spacing` apart; `children` is a `Vector[View]` |
| `grid(children)` | Children on a grid of columns, each spanning what its `cell` says, the whole width without one |
| `scroll(child, offset, height)` | `child` in a window `height` tall, scrolled down by an `IntSignal` |
| `scroll(child, offset)` | `child` in a window as tall as layout makes it: under `flex()` in a column it fills what the other children leave, and anywhere else it is as tall as its content, up to the room offered |
| `reactive(body)` | The view `body` builds each time it is drawn, from the [pointer over it and the theme in force](#hover) |
| `divider(thickness = 1)` | A line across its container |

| Modifier | Effect |
| --- | --- |
| `padding(n)`, `pad(top, right, bottom, left)` (each defaulting to 0), `padded()` | Inset on every side, on the sides named, or by the theme's padding |
| `panel()` | On a surface the theme draws |
| `background(color, radius = 0)` | The rectangle behind it filled with a [colour](#colours), its corners rounded by `radius` |
| `border(color, width = 1, radius = 0, dash = 0)` | Outlined `width` thick inside the rectangle it was given, so nothing moves; dashes `dash` long where `dash` is not 0 |
| `foreground(color)` | The text inside drawn in `color`; the innermost one in force wins |
| `tinted(color)` | The controls inside in `color` where they name no `Role`: the theme's primary colour |
| `textStyle(style)`, `fontSize(pt)` | The text inside at one of the theme's sizes (`Display`, `Title`, `Body`, `Caption`), or at `pt` points |
| `frame(w, h)` | Exactly `w` by `h` |
| `flex(n = 1)` | `n` shares of a column's leftover height or a row's leftover width; the last link of a chain |
| `cell(span, offset = 0)` | `span` of a grid's columns after skipping `offset`; the last link of a chain |
| `onTap(f, id = 0)` | Calls `f` when tapped, and with a nonzero `id` [from the keyboard](#any-view-from-the-keyboard) too |
| `named(name)` | A name a snapshot reports and a tap by key finds; nothing is drawn differently |
| `restyle(f)` | Drawn, with everything inside it, in the [theme](#the-theme) `f` answers when handed the theme in force around it |

`weight()` answers the shares a view asks of its container's leftover: 0 for a leaf and any modifier
but `flex`, 1 for a spacer and `n` for `flex(n)`.

A view's children cross into syslui as [a collection of handles](https://avinlang.dev/spec/sysl-bindings/#collections-of-handles):
each is shared for the call, so one view may be the child of several containers, and a container
outlives the vector it was made from. A view closed with `close()` and then given to a container
stops the program at the call:

```text
avin: trap: `View` is closed
  at main.avin:11:13
```

### Colours

A colour is an `int` holding `0xRRGGBB`, as syslui draws it, so a hex literal is one: there is no
alpha, since nothing in syslui composites. syslui takes it as a `u32`, which an Avin `int` reaches as
any [integer parameter](https://avinlang.dev/spec/sysl-bindings/#integer-parameters) does, converted with a check: a
negative colour stops the program where the modifier was called.

```text
avin: trap: value out of range for u32
  at main.avin:11:12
```

| Function | Colour |
| --- | --- |
| `rgb(r, g, b)` | Of the channels `r`, `g` and `b`, each from 0 to 255; a channel outside that range stops the program |
| `mix(a, b, pct)` | `a` moved toward `b` by `pct` percent, channel by channel; a percentage outside 0 to 100 is taken as the nearer end |
| `lighten(c, pct)`, `darken(c, pct)` | `c` moved toward white, or black, by `pct` percent |

```text
text("Saved").foreground(0xFFFFFF).padding(8).background(darken(0x3E9B5F, 20), 6)
```

A scroll's offset is the application's, an `IntSignal` or a `State[int]`, so it survives the tree
being built again. A drag or the wheel moves it and stops it at either end; an offset the
application sets is drawn as it is.

```text
val offset = state(0)
column([header(), scroll(column(rows), offset).flex(), footer()])
```

### The theme

`Theme` mirrors syslui's: one colour a `Role`, `onFill`, `ink`, `inert`, `ground`, `panel`, `edge`,
`alt`, `selection`, the metrics `radius`, `pad`, `hoverLift`, `pressSink`, `edgeLift`, `soft` and
`labelLift`, a `table: TableStyle`, the grid's `columns` and `gutter`, and `text: TextSizes`. Every
control, the code editor included, reads its colours from the theme in force where it is drawn.
`t.color(role)` answers a role's colour.

| Function | Theme |
| --- | --- |
| `Theme.dark()` | The dark theme, which a tree is drawn in when nothing restyles it |
| `Theme.light()` | The light theme |
| `Theme.system()` | `Theme.dark()` while the machine is set to a dark interface, `Theme.light()` otherwise |
| `appearance()` | The system's setting as the running window last heard it: `Appearance.Light` or `Appearance.Dark`; `Light` where the platform has none, and before `run` starts |

`restyle(f)` is the modifier that changes it for a subtree; `f` is handed the theme in force around
it, so two restyles nest and the inner one sees the outer one's work. An application's whole tree
is drawn in the theme its `app(…, theme = …)` answers ([below](#theme-and-appearance)).

```text
editor.restyle(_ -> Theme.dark())
```

### Hover

`reactive(body)` builds its view each time it is drawn, handing `body` an `Interaction` and the theme
in force. `Interaction(hover, press)` mirrors syslui's: `hover` eases from 0 to 1 while the pointer
rests over the rectangle the view was given, and `press` while it is held down inside it;
`hovered()` and `pressed()` are each past one half.

```text
reactive((i, t) -> text(name).padding(4).background(if i.hovered() then t.selection else t.panel))
```

## Controls

| Function | Control |
| --- | --- |
| `button(label, onTap, role = Primary, variant = Filled, id = 0)` | Calls `onTap` when tapped |
| `switch(on, role, onChange, id)`, `checkbox(on, label, role, onChange, id)` | Flip a `BoolSignal` |
| `radio(chosen, at, label, role, id)`, `radioGroup(labels, chosen, role, spacing = 6, id = 0)` | Make an `IntSignal` hold an option's index |
| `slider(value, lo, hi, width, step, role, id)` | Over an `IntSignal` and `int` bounds, or a `RealSignal` and `real` bounds; a step of zero moves by one, or continuously |
| `progress(fraction, width, role)`, `meter(value, lo, hi, width, band, target, role)` | Show a value; take no input |
| `textField(text, id, width, hint, onEnter, onEscape, onChange)`, `textArea(text, id, width, rows, hint, onEscape, onChange)` | Edit a `StringSignal`, focused by a nonzero `id` |
| `tabs(labels, chosen, body)` | Headers over an `IntSignal`, and the view `body` answers for the chosen index |

`Role` (`Primary`, `Secondary`, `Accent`, `Success`, `Warning`, `Error`) names which of the theme's
colours a control takes, and `Variant` (`Filled`, `Outline`, `Dashed`, `Soft`) how it wears it; both
are [mirrors](https://avinlang.dev/spec/sysl-bindings/#mirrors) of syslui's enums. Every callback a control is given runs
on the thread that runs the frame loop, the thread that called `run`, so none is `@threaded`.

### Told of the user's changes

`switch`, `checkbox`, `textField` and `textArea` take an `onChange`, called with the new value after the
user changed it, by a tap or by keys. The signal already holds the value, so a handler may read either:

```text
checkbox(grid, "Grid", onChange = on -> save("grid", on))
textField(query, 1, onChange = s -> search(s))
```

It is never called for a value the program sets, so a handler that sets the signal itself does not call
itself, nor for a key that leaves the text as it was.

### Controls from the keyboard

A control given a nonzero `id` can have the keyboard, as a text field does. Without one it takes no keys
and is drawn as it always was. The ids are the window's, shared with its fields and editors, so no two
are the same.

```text
column([
  textField(name, 1),
  checkbox(news, "Send me news", id = 2),
  radioGroup(["Monthly", "Yearly"], plan, id = 3),
  button("Save", save, id = 4),
])
```

A ring shows which control has the keyboard, and Space or Enter presses it, once however long the key is
held. In a `radioGroup`, which is one place to the keyboard, the arrows choose, wrapping round; a `radio`
made on its own has its own `id`, and the arrows do nothing. A tap on a control with an `id` gives it the
keyboard. `focusNext()` and `focusPrevious()` move it from one view with an `id` to the next in the order
they are drawn, and an application [gives them to Tab](#keys-closing-font-and-size).

### Any view from the keyboard

`onTap(f, id)` with a nonzero `id` does the same for any view, such as a cell of a board: the moves stop at
it, Space and Enter call `f`, and a tap calls `f` and gives it the keyboard. Its ring is drawn inside its own
rectangle, so cells that touch cover none of it. A modifier written after `onTap` draws over the ring, so a
`border` goes before it. Without an `id` the view is reached by the pointer alone and is drawn as it always
was.

`onTapAt(f, id)` is `onTap` told where: `f` is handed `Some((x, y))`, in points from the view's own top left
corner, or `None` when the keyboard did it. A link on a page is a rectangle that `f` looks the point up in.

This board is played with Tab, Shift+Tab and Space, or with the pointer:

```avin
import dev.avinlang.ui.{
  Key, Press, State, View, app, column, focusNext, focusPrevious, row, run, spacer, state
}

val Across = 4
val Down = 3

// A square that a tap, Space or Enter turns on or off. The ids are 1 to 12.
cell(lit: State[Vector[bool]], at: int) -> View
  val flip = () -> lit.update(v -> v.updated(at, not v(at)))
  val color = if lit.get()(at) then 0xE0B040 else 0x305070
  spacer().background(color).frame(40, 40).onTap(flip, id = at + 1)

board(lit: State[Vector[bool]]) -> View =
  column((0..<Down).map(y ->
    row((0..<Across).map(x -> cell(lit, y * Across + x)).toVector)).toVector)

main() -> int
  val lit = state(Vector.fill(Across * Down, false))
  val onKey = (p: Press) ->
    if p.key != Key.Tab then false
    else
      if p.shift then focusPrevious() else focusNext()
      true
  run(app("Board", () -> board(lit), width = 160, height = 120, onKey = onKey)) match
    Ok(_) -> 0
    Err(message) ->
      eprintln(message)
      1
```

## Drawings and icons

`path()` answers an empty `Path`, built a step at a time; `icon` shows some paths as one square glyph and
`drawing` in a box of any proportions, for a chart or a figure. The coordinates are the box's own, y
growing downward.

| Function | |
| --- | --- |
| `icon(paths, size, view = 1.0, label = "")` | The paths `size` points square, in a box `view` wide |
| `drawing(paths, width, height, scale = 1.0, fillWidth = false, notes = [], label = "")` | The paths in a box `width` by `height`, a unit taking `scale` points; with `fillWidth`, as wide as the room it is given and as tall as keeps the proportions |
| `note(text, x, y, across = Leading, down = Leading, color = Ink)` | Text at a point of a drawing's box; `across` and `down`, each an `Align` (`Leading`, `Centre`, `Trailing`), say which part of it is on the point |
| `moveTo(x, y)`, `lineTo(x, y)`, `quadTo(x1, y1, x, y)`, `cubicTo(x1, y1, x2, y2, x, y)` | A path's steps: to a point, a straight line, and curves through one or two control points |
| `arc(cx, cy, r, a0, a1, ccw = false)`, `arcTo(rx, ry, rotation, large, sweep, x, y)`, `circle(cx, cy, r)` | Part of a circle by its angles in radians, part of an ellipse to a point, a whole circle |
| `closeLine()` | A straight line back to where the line began. `close()` is every handle's own, and gives the path back |
| `fill(paint = Ink)`, `stroke(width = 1.5, paint = Ink)`, `noStroke()` | How the path is painted; a new one is outlined in the ink and not filled |

A `Paint` is `Clear`, `Ink`, the colour of the text around it, `Tone(role)`, a colour of the theme's, or
`Solid(color)`. Lines and notes keep their size when a drawing's box is scaled, and everything is cut at
the edge of the box, so leave a margin round what must be whole. Build a path whole before giving it to a
view.

```avin
sales() -> View
  val axes = path()
  axes.moveTo(30.0, 10.0)
  axes.lineTo(30.0, 80.0)
  axes.lineTo(190.0, 80.0)
  axes.stroke(1.0)
  val line = path()
  line.moveTo(30.0, 80.0)
  line.lineTo(110.0, 35.0)
  line.lineTo(190.0, 50.0)
  line.stroke(2.0, Paint.Tone(Role.Accent))
  val zero = note("0", 26.0, 80.0, Align.Trailing, Align.Centre)
  drawing([axes, line], 200.0, 100.0, notes = [zero], label = "Sales")
```

## Pictures

An `Image` is a picture in memory, decoded once and shown in as many trees as the program likes.

| Function | |
| --- | --- |
| `loadImage(file)`, `imageFromData(bytes)` | The picture in a PNG, JPEG, BMP, GIF, TGA, PSD, HDR, PIC or PNM file, or in the bytes of one; `None` where there is none that can be read |
| `width()`, `height()` | An image's size in pixels |
| `imageFromPixels(pixels, width, height, stride)` | The picture whose pixels are in memory; see below |
| `img.replacePixels(pixels, stride)` | New pixels in the same picture, on the next frame |
| `nativeImage(img, x = 0, y = 0, room = None)` | The picture with each pixel on one of the display's |
| `nativeOffset(img, room, x, y)` | The nearest `(x, y)` at which `nativeImage` leaves no gap it could fill |
| `sized((w, h) -> view)` | The view made for the room layout gives it, in points |
| `image(img, fit = Contain, radius = 0)` | The picture at its own size, a point to a pixel |
| `imageSized(img, w, h, fit = Cover, radius = 0)` | The picture in a box `w` by `h` points |
| `density()` | How many of the window's pixels a point is: 2 on a Retina display |
| `windowSize()` | The window's width and height in points |

A `Fit` says how a picture goes into a rectangle of another shape: `Stretch` fills it and changes the
proportions, `Contain` shows the whole picture and leaves a gap, `Cover` leaves none and cuts two sides.
Under `flex()` a picture fits the room it is given.

**A program that has asked for `density()` or `windowSize()` is built again when the answer changes**, so a
tree made from them follows the window as it is resized or moved to another display. With no window
running the answers are 1 and `(0, 0)`, which is also what the first of the two builds `run` makes before
the first frame reads.

**Close an image as soon as another takes its place.** Its pixels, four bytes each, are outside the
collector's heap: the collector sees a small object, and gives an image nobody closed back only when it
next runs, which may be long after the memory is wanted. A tree holds the pictures it shows, so closing one
that is on screen is safe, and its memory goes when the tree does. A closed image given to `image` or
`imageSized` stops the program.

```avin
import dev.avinlang.ui.{
  Fit, Image, View, app, column, density, image, imageSized, loadImage, row, run, spacer, text,
  windowSize
}

var shown: Option[Image] = None

show(file: string)
  val next = loadImage(file)
  shown.foreach(old -> old.close())
  shown = next

// Pixel for pixel in the middle of the window where there is room for that, and otherwise shrunk to fit.
screen() -> View = shown match
  Some(img) ->
    val (w, h) = windowSize()
    val across = int(real(img.width()) / density())
    val down = int(real(img.height()) / density())
    if across > w or down > h then image(img)
    else
      val page = imageSized(img, across, down, Fit.Stretch)
      column([spacer(), row([spacer(), page, spacer()]), spacer()])
  None -> text("no picture")

main(args: Vector[string]) -> int
  if args.length > 0 then show(args(0))
  run(app("Picture", screen)) match
    Ok(_) -> 0
    Err(_) -> 1
```

A picture shown at its size in pixels divided by the density is drawn pixel for pixel where the density is
a whole number and the size comes out in whole points: on a Retina display, a picture an even number of
pixels each way. At a density between whole numbers it is resampled.

### Pages a program draws itself

`imageFromPixels(pixels, width, height, stride)` makes a picture of pixels in memory, a `ByteView` (or a
`MutByteView` or `ByteBlock`) of `avin.c`, whose rows begin `stride` bytes apart. A pixel is a 32-bit
number in the machine's own order, `0xAARRGGBB`, each colour already multiplied by the alpha: what Cairo's
ARGB32 image surfaces hold, once flushed. The pixels are copied, so one block of memory does for page after page.
Sizes that cannot be right stop the program with a message that says which. `img.replacePixels(pixels, stride)`
puts new ones of the same width and height into a picture and asks for a frame.

**`nativeImage` shows a picture with each of its pixels on one of the display's**, at any density and wherever
layout puts it, so nothing is resampled. Draw the page at `density()` times its size in points, and it is as
sharp as the display is. Where there is less room it shows the part beginning at the picture's pixel `(x, y)`,
and it tells `room`, a `Signal[Size]` of the program's own, how many pixels it has:

    val room = signal(Size(0, 0))
    val (x, y) = nativeOffset(page, room.read(), left.read(), top.read())
    nativeImage(page, x, y, Some(room)).flex()

**`sized` builds a view for the room it is given**, a width and a height in points, so a page is fitted to
its pane rather than to the window. Its function is called each time the view is drawn: keep the signals and
pictures outside it, and draw a page there only where the page or its size has changed, as this program does.

```avin
import avin.c.ByteBlock

import dev.avinlang.ui.{Image, View, app, density, imageFromPixels, nativeImage, run, sized}

var shown: Option[Image] = None

// A grey page `w` by `h` pixels with a line one pixel wide round it, in place of the one shown.
draw(w: int, h: int) -> Image
  val pixels = ByteBlock(w * h * 4)
  for y in 0..<h
    for x in 0..<w
      val edge = x == 0 or y == 0 or x == w - 1 or y == h - 1
      for i in 0..<4 do pixels((y * w + x) * 4 + i) = byte(if i == 3 or not edge then 0xFF else 0)
  val next = imageFromPixels(pixels, w, h, w * 4)
  shown.foreach(old -> old.close())
  shown = Some(next)
  next

page() -> View = sized((w, h) ->
  val (across, down) = (int(real(w) * density()), int(real(h) * density()))
  nativeImage(shown match
    Some(img) if img.width() == across and img.height() == down -> img
    _ -> draw(across, down)))

main() -> int
  val view = page().padding(20)
  run(app("Page", () -> view, () -> 0x707880)) match
    Ok(_) -> 0
    Err(_) -> 1
```

## Signals

A control that holds a value reads and writes a **signal**: a handle on one instance of syslui's
`Signal[T]`, made by `intSignal`, `realSignal`, `boolSignal` or `stringSignal` and read and written
with `read()` and `set(v)`. The four classes are `IntSignal`, `RealSignal`, `BoolSignal` and
`StringSignal`, one for each instance a control takes.

A control writes the application's own signal, the one the program made and holds, never a copy:
a tap's write is read by the program at once, the next build of the tree shows it, and every other
control over the same signal shows it too. A signal outlives the views made over it, so a tree
built afresh each frame hands its controls the same signals each time:

```text
val done = boolSignal(false)
val tree = () -> column([switch(done), checkbox(done, "Done"), text(s"done=${done.read()}")])
// a tap on the switch: done.read() is true at once, and the next tree() shows the checkbox checked
```

Work [handed to the main thread](#threads) and a control may both write one signal in a frame: the
work runs at the frame's start and the control's write comes after it, each is one write, and the
later is the value the build shows.

Every `set` is one write, whatever it writes, and `invalidate()` is one more; `writes()` answers how
many there have been. The frame loop builds the tree again on the frame after the count has moved,
so a program keeping its state in Avin variables changes them and calls `invalidate()`.

A write made while the tree is being built, or while it is drawn, is built from on the next frame. So a
function that builds the tree and writes every time it is called is called for every frame, and its window
never rests. Write only when something has changed. The loop builds the tree once before the first frame and
again in it, so a program that writes nothing has its tree built twice.

## The dock

syslui's **dock** is a centre that is always there and tool windows around it on three edges,
`DockEdge.Left`, `DockEdge.Right` and `DockEdge.Bottom`, each edge showing at most one tool at a
time. A `Dock` is the arrangement and lives as long as the application; `docked` is its view, built
with the rest of the tree:

| Function | |
| --- | --- |
| `dock(left, right, bottom, sideMin = 180, bottomMin = 104, centerWidth = 220, centerHeight = 140)` | A `Dock` whose side tools are as wide, and bottom tool as high, as the three `IntSignal`s hold; a drag on a rule writes its signal, and a double-click puts it back |
| `d.register(id, edge, shown = false)` | Adds a tool; `Err` for an id that is empty, holds white space, or is taken |
| `d.show(id)`, `d.hide(id)`, `d.toggle(id)` | Shows a tool, hiding what its edge showed; hides it; or flips it |
| `d.move(id, edge)`, `d.cycle(id)` | Docks a tool on `edge`, or the next edge round, and shows it there |
| `d.maximize(id)`, `d.restore()` | Shows one tool over the whole dock, or puts every tool back |
| `d.has(id)`, `d.visible(id)`, `d.edgeOf(id)`, `d.shownAt(edge)`, `d.maximized()`, `d.ids()` | What the dock holds |
| `docked(d, center, tool)` | The view of `d` around `center`; `tool(id)` is asked for the view of each tool that can be seen, and only those |

Every command is a write, so the next frame builds the tree again, and a command naming an id that
is not registered changes nothing.

`d.arrangement()` is everything an application keeps between runs as a value, a
`DockArrangement(left, right, bottom, places)` of `DockPlace(id, edge, shown)`s, and `d.apply(a)`
takes one on. Its text form round-trips: `toText()` writes it, and `DockArrangement.parse(text)`
reads it back or answers `Err(DockTextError(line, message))` for the first line that is wrong:

```text
dock 1
sizes 260 244 192
tool project left shown
tool structure right hidden
```

A maximize is not part of an arrangement, and applying one ends it. A tool an arrangement lists that
is not registered is passed over, and one it does not list keeps its place.

## The code editor

A `Document` is a text held as rows, with a caret and a selection, undo and redo, and the line
ending of the text it was made from; `document(text)` makes one. A position is a `Pos(row, col)`,
and **its column is a byte offset into the row's UTF-8**, the unit Avin's strings are sliced by, so
`d.line(p.row).slice(0, p.col)` is the text before it; `displayColumn(s, col)` is the cell it is
drawn in, a tab four cells, and `columnFor(s, x)` the column a cell falls in.

| Method | |
| --- | --- |
| `lineCount()`, `line(row)`, `text()`, `selected()`, `lineEnding()` | The text; `text()` writes every break as the first one in the text was, `\n` or `\r\n` |
| `caret()`, `anchor()`, `selStart()`, `selEnd()` | The selection, from the anchor to the caret, and in text order |
| `go(row, col, extend)`, `selectRange(a, b)`, `selectAll()`, `vertical(delta, extend)`, `horizontal(delta, extend, byWord)` | Moves the caret, extending the selection or not; `vertical` moves `delta` rows, and `horizontal` one character or word in the direction of `delta`'s sign |
| `insert(s)`, `erase(direction)` | Puts `s` in place of the selection, or erases it or one character before (`-1`) or after (`1`) the caret; each is one undo step |
| `undo()`, `redo()`, `canUndo()`, `canRedo()`, `dirty()`, `markSaved()` | The history, and whether the text has changed since it was saved |
| `find(query, from)`, `findNext(query)` | The next match at or after `from`, or selects the next match after the caret, wrapping round |

`codeEditor(doc, id, width = 640, rows = 24, highlighter = plainHighlighter(), onClipboard)` is the
`Editor` that draws a document in a grid of cells with line numbers, focused by a nonzero `id`. An
`Editor` is a `View`: it goes in a `Vector[View]` and takes every modifier, `frame` included.
`e.press(p)` gives it a key, a `Press(key, shift, ctrl, alt, cmd)` whose `Key.Typed(c)` letter is
lower case, and answers an `Outcome`:

| Key | `Outcome` |
| --- | --- |
| ⌘C, ⌘X | `Copy(text)`, `Cut(text)` of the selection, a cut already taken out as one undo step; `Handled` with nothing selected |
| ⌘V | `Paste`: hand the clipboard to `e.paste(text)` |
| ⌘Z, ⌘⇧Z, ⌘A | `Handled`, having undone, redone or selected everything |
| anything not an editor's | `Ignored` |

Keys reaching an editor through the window go to `onClipboard` instead, which is where an
application reaches its clipboard. `e.scrollBy(rows, cols)`, `e.revealLine(row)`, `e.reveal()`,
`e.firstRow()`, `e.firstColumn()` and `e.posAt(x, y)` place the text in the editor, and `e.spans(row)`
are a row's colours as the highlighter gave them. The highlighter is a `LineHighlighter` handle;
`plainHighlighter()`, which colours nothing, is the one Avin can make.

## The application

| Function | |
| --- | --- |
| `app(title, tree, width = 900, height = 660, onKey, onQuit, font = "", size = 15.0, theme = () -> Theme.system(), onWheel, onFullscreen)` | An `App`: the window's title, the function building its tree, its size in points, the application's keys and close request, the font file and text size, the theme it is drawn in, and its hearing of [the wheel](#the-wheel) and [full screen](#full-screen). The window behind the tree is the theme's `panel` colour. Nothing is opened |
| `app(title, tree, ground, …)` | The same with a colour of the program's own behind the tree: `ground: () -> int` answers it, `0xRRGGBB`, once a frame ([below](#theme-and-appearance)) |
| `typing()` | Whether a view that is typed into has the keyboard: `true` while a text field or an editor is focused, as of the last frame drawn; `false` for a button, a slider or another control, and with no window running |
| `focus(id)` | Gives the keyboard to the text field, editor, control or view given `onTap` made with that nonzero `id`, once a frame after the events and before the draw; two requests in one frame leave the last, and a tap in the same frame beats the request. An `id` no view has yet holds the focus: the old view loses the keyboard, `typing()` reads `true`, and the view takes the keyboard on the first frame it appears |
| `focusNone()` | Takes the keyboard from whichever view has it, applied as `focus` is, so `typing()` reads `false` afterwards |
| `focusNext()`, `focusPrevious()` | Gives the keyboard to the next view with an `id`, or the one before, in the order the last frame drew them, wrapping round and passing over what a dialog covers. Applied as `focus` is, each call counting: after `focus(3)`, `focusNext()` is the view after 3 |
| `run(a)` | Opens the window and runs the frame loop until the window is closed or `stop()` is called; `Err` holds SDL's sentence where the window could not be made |
| `stop()` | Ends the loop after the frame it is in, which is drawn, and written to its file where `saveFrame` asked. Called while the first tree is built, it ends the loop after the first frame |
| `setTitle(title)` | Retitles the running window; `false` with none |
| `saveFrame(file)` | Writes the next finished frame to a PNG file |
| `redraw()` | Asks for one more frame, without building the tree again ([below](#a-window-at-rest)) |

`run` is `blocking`: while the loop waits for events the thread is safe for the collector, and it is
running for each call of `tree` and `ground` and every control's callback. A window runs on the
[main thread](https://avinlang.dev/spec/threads/#lightweight-threads), the operating system thread `main` was called
on, which is never a lightweight thread; at the start of every frame the loop runs the
[work other threads have handed it](#threads), and when the loop ends `run` runs what is still
waiting before it returns. `ground` answers an `int`, as every [colour](#colours) is, which Sysl takes
as the `u32` syslui asks for, [checked](https://avinlang.dev/spec/sysl-bindings/#callbacks): an answer below 0 stops the
program.

Only the account at the screen can open a window: `run` from a process with no window session waits
for one for ever. A test draws [with no window](#testing-an-interface-without-a-screen) instead.

### A window at rest

A window where nothing happens draws nothing and takes next to no processor time: the loop sleeps, and the
window keeps the frame it has. It wakes by itself for

- input, and whatever else the system says of the window: shown again, uncovered, resized, moved to another
  display, or the machine set to light or dark;
- the interface's own changes that are due, such as a hover easing to its colour, and a button held down;
- a write to the state, `invalidate()`, a focus request, `saveFrame` and `stop()`;
- what another thread sends, asks or posts, and a file dialog's answer;
- a thread [pinned to the main thread](#threads) that has something to do: one started, or whose wait is over.

So `ground`, `tree` and a drawing are asked again only when there is a frame to draw. A colour or a
drawing that changes with time says so with `redraw()`, each time it is asked and for as long as it goes
on changing; the window sleeps again once it stops:

```avin
import avin.time.{Duration, monotonic, seconds}
import dev.avinlang.ui.{View, app, button, column, redraw, run}

// Brightens from black to grey over `length`, from `start` on.
private shade(start: Duration, length: Duration) -> int
  val passed = monotonic() - start
  if passed >= length then 0x808080
  else
    redraw()
    int(passed.micros * 0x80 / length.micros) * 0x010101

main()
  var start = monotonic()
  val tree = () -> column([button("Again", () -> start = monotonic())])
  _ = run(app("Fade", tree, () -> shade(start, seconds(2))))
```

`redraw()` may be called on any thread, so one that sleeps and calls it draws a clock's face once a
second. It builds no tree: what the tree shows changes by a write to the state. A tree function that
writes each time it is called is called for every frame, and keeps the window awake.

### Keys, closing, font and size

`onKey: Press -> bool` is where an application's shortcuts go. It hears every key that reaches the
window, **before the focused view does**: answering `true` keeps the key from the view, and `false`
passes it on, so an editor still gets the ⌘C it owns while the application takes ⌘O. A letter, digit or
punctuation key held with the shortcut key (Command on a Mac, Control elsewhere) arrives as
`Key.Typed`, named in lower case, with the modifiers in the `Press`, and Escape, Tab, Enter, the arrows,
the page keys and the function row arrive with or without one. A plain letter typed into a field is text
and never reaches `onKey`, and with no field or editor focused it is a
[plain character](#plain-characters) and does. An application whose shortcuts are named keys such as
Escape asks `typing()` first and answers `false` while it is `true`, so the key goes on to the field. The
default answers `false` to every key.

```avin
val onKey = (p: Press) ->
  if p.cmd and p.key == Key.Typed("o")
    openFile(opened)
    true
  elif p.key == Key.Escape and not typing()
    closePanel()
    true
  else
    false
```

Tab does nothing of its own, since an editor types it. An application gives it to the keyboard's moves,
answering `true` so that no view types it:

```avin
val onKey = (p: Press) ->
  if p.key != Key.Tab then false
  else
    if p.shift then focusPrevious() else focusNext()
    true
```

- **Keys typed before a focus request go to the view that had the keyboard then**, and those typed after it
  to the new one, though all arrive in one batch of events: a name typed quickly, Tab and the next word
  each land in their own field.
- **`typing()` is `false` for a focused control, and for a slider that has the keyboard.** Space, Enter and
  the arrows may still be that control's, so an application with a plain shortcut on one of those leaves it
  alone while a control might have the keyboard.

`onQuit: () -> bool` runs when the window is asked to close, by its close button or by the system's
Quit: `true` lets it close, and `false` keeps it open, after which the application can ask the user
and call `stop()` itself. The default answers `true`.

`font` is the font file every text is drawn in, or `""` for one the machine has (Arial on a Mac), and
`size` the text size in points; both are syslui-sdl's defaults when left out.

### Plain characters

While neither a text field nor an editor has the keyboard, `onKey` hears the characters typed too, so `q`
can close a window and Space turn a page with no modifier. Each is a `Key.Typed` of **the character, not
the key**, as the keyboard's layout makes it:

- `Key.Typed("+")` is plus wherever the layout keeps it, on the keypad too, and the `Press` says whether
  Shift was held for it. So compare `p.key`, not the whole `Press`. A capital is `Key.Typed("Q")`, with
  Shift or with Caps Lock.
- A character made with Option on a Mac, or with AltGr, arrives as that character. A key held with
  Command, or with Control, is a chord as before, and a modifier by itself is nothing.
- **A program that acts on a chord checks for its modifier**, `p.cmd and p.key == Key.Typed("o")`: without
  the check the plain letter does the same.
- A key held down arrives again and again. `repeating()`, asked in `onKey`, is `true` for every one but the
  first: zooming acts on all of them, and what flips something, such as full screen, on the first only.
- While a field or an editor has the keyboard, no character arrives here, so none is taken out of a word
  being composed with an accent or an input method. Nor does one typed just after the program has moved the
  keyboard, until `typing()` can answer for the view it went to. With nothing typed into, nothing composes:
  a key that only starts an accent arrives as the accent, where the layout names it so.
- **Space is a focused control's too, as Enter is.** `onKey` hears both first, and the control is pressed
  where it answers `false`. `focused()` is the `id` of the view that has the keyboard, a control as well as a
  field, and 0 for none, so an application that takes Space answers `false` where `focused() != 0`.

### The wheel

`onWheel: (real, real) -> bool` hears every turn of the wheel and every move of a trackpad, wherever the
pointer is, **before any view does**. It is handed how far the content is to move, in points: `dx` to the
right and `dy` down, so `dy` is below zero for what is further down a page, and `offset - dy` is where to
scroll to. That is the distance a `scroll` moves for it, already in the direction the user has set, and a
slow glide comes in fractions of a point. `true` means it was used, and `false` passes it on to the views
under the pointer, which is what the default answers.

`view.onWheel(f, once = false)` hears it for one view, in whole points, while the pointer is over the view.
**The order is**: the application's `onWheel`; then the innermost `scroll`, editor or view with an `onWheel`
under the pointer; then the ones around it, outwards. The first that uses a turn keeps it.

- **Use the application's** for what the wheel does wherever the pointer is, or in place of every `scroll`:
  a map that zooms, a wheel that is to do nothing.
- **Use a view's** for one pane of several, and for what happens **at the end of a `scroll`**, by putting it
  round the `scroll`. A `scroll` leaves only a turn that finds it at its end already: the glide that brought it
  there is not passed on, however long a trackpad goes on gliding, until the wheel has rested for a third of
  a second.
- **`once = true` is for a step**, such as a page: after `f` has answered `true` nothing hears the wheel until
  it has rested, so one flick turns one page. Without it `f` hears every turn, as a zoom needs.
- An `f` that goes by `dy` answers `false` where that is 0, or a sideways glide is used up for nothing.

```avin
import dev.avinlang.ui.{
  IntSignal, Key, Press, View, app, focused, fullscreen, intSignal, repeating, run, scroll,
  setFullscreen, stop, text
}

val Tall = 1200
val Room = 400

// A page as tall as `Tall`, seen through a window `Room` high.
page(number: int, offset: IntSignal) -> View =
  scroll(text(s"Page $number").frame(300, Tall), offset, Room)

main() -> int
  val number = intSignal(1)
  val offset = intSignal(0)
  val end = Tall - Room
  // To the page after or before this one, and whether there is one.
  val turn = (forward: bool) ->
    if not forward and number.read() == 1 then false
    else
      number.set(number.read() + (if forward then 1 else -1))
      offset.set(if forward then 0 else end)
      true
  // Down by `d` points, or to another page from the end of this one.
  val move = (d: int) ->
    val at = offset.read()
    if (d > 0 and at == end) or (d < 0 and at == 0) then _ = turn(d > 0)
    else offset.set((at + d).max(0).min(end))
  val onWheel = (dx: int, dy: int) -> if dy == 0 then false else turn(dy < 0)
  val onKey = (p: Press) -> p.key match
    Key.Typed("q") ->
      stop()
      true
    Key.Typed("f") ->
      if not repeating() then _ = setFullscreen(not fullscreen())
      true
    Key.Typed(" ") if focused() == 0 ->
      move(if p.shift then -Room else Room)
      true
    _ -> false
  val tree = () -> page(number.read(), offset).onWheel(onWheel, once = true)
  run(app("Pages", tree, width = 300, height = Room, onKey = onKey)) match
    Ok(_) -> 0
    Err(message) ->
      eprintln(message)
      1
```

### Full screen

| Function | |
| --- | --- |
| `setFullscreen(on)` | Puts the running window over the whole screen, or back in its frame. It answers whether the system took the request, `false` with no window running |
| `fullscreen()` | Whether the window is over the whole screen now; `false` with none |

The change may come after the call, a Mac's when its animation is over, and the user makes it too, with the
window's own button. Either way the tree is built again when it has happened, so a tree that reads
`fullscreen()` follows the window, and `app`'s `onFullscreen: bool -> unit` is called with the new state at
the start of the next frame, once for each change. There is no window yet while the first tree is built, so a
program that starts full screen posts the request before `run`: `post(() -> _ = setFullscreen(true))`.

### Ctrl-C at the terminal

Ctrl-C asks the window to close as its close button does, so `onQuit` can save the program's work. A
callback that never returns keeps `onQuit` from hearing it, and then the program ends all the same:

```avin
import dev.avinlang.ui.{app, button, run}

main()
  val tree = () -> button("Count", () ->
    var n = 1
    while n > 0 do n = n rem 10 + 1)
  println(run(app("Stuck", tree)))
```

- **A request not heard within about two seconds ends the program**, by the signal, as Ctrl-C ends a
  program without a window: nothing is printed, no exit hook runs, and the shell sees the usual status.
- **A second Ctrl-C ends it at once**, whether the first was heard or not, so it also ends a program whose
  `onQuit` answered `false` or never returns.
- **A program that has heard the request is not hurried**: `onQuit` may take as long as saving takes, and
  one that answers `false` to ask the user first keeps its window open for as long as they think.
- **The terminate signal, which `kill` sends, does the same.** A terminal that is closed ends the program
  at once, without asking `onQuit`.
- **A program that watches either signal itself**, with `signal.watch` of `avin.signal`, keeps it: the
  window is not asked to close, and nothing ends the program but the program. Once `run` has returned,
  and in a program that never calls it, both signals do what they did before.
- **A program started with a signal ignored goes on ignoring it**, as one that a script starts with
  `program &` ignores Ctrl-C.

### Theme and appearance

`theme: () -> Theme` answers the [theme](#the-theme) the whole tree is drawn in, and is asked each
time the tree is built. The default, `Theme.system()`, follows the machine's light or dark setting
live: when the setting changes the window hears it and builds the tree again. Passing
`() -> Theme.dark()` keeps the interface dark whatever the machine is set to, on a light-mode Mac
and under SDL's dummy driver alike. A function reading the application's own state changes the
theme at run time, from the next frame built after that state is written:

```text
val dark = state(true)
run(app("Forge", tree, theme = () -> if dark.get() then Theme.dark() else Theme.light()))
```

The window's own colour behind the tree, its ground, is the `panel` of the theme the tree was built
in, so it changes together with the text on it.

A program that gives `app` a `ground` keeps it, whatever the theme. A fixed ground does not follow the
theme while the text on it does: under `() -> 0x1E1E2E` the light theme's dark text cannot be read. A
program with a fixed ground fixes its theme too:

```text
run(app("Night", tree, () -> 0x1E1E2E, theme = () -> Theme.dark()))
```

## The clipboard

| Function | |
| --- | --- |
| `clipboardText()` | The clipboard's text as an `Option[string]`: `None` when it holds no text, or only the empty string |
| `setClipboardText(text)` | Replaces the clipboard's text; `false` when SDL refused |

```avin
if setClipboardText(selection) then status.set("copied")
clipboardText() match
  Some(t) -> insert(t)
  None -> ()
```

The clipboard is SDL's, which `run` brings up with the window, so both calls belong in a running
application: in `tree`, a control's callback or work posted to the main thread. With SDL not up,
writing answers `false` and reading `None`. What SDL answers is copied into a string of the
program's own. On SDL's dummy video driver the clipboard is SDL's own, kept in the process, which
is how `tests/clipboard` checks it with no display.

## File dialogs

| Function | |
| --- | --- |
| `openFile(answer, filters = [], location = "", many = false)` | Asks the user to pick an existing file, or several with `many` |
| `openFolder(answer, location = "", many = false)` | Asks the user to pick a folder, or several with `many` |
| `saveFile(answer, filters = [], location = "")` | Asks the user to name a file to write; the panel asks before choosing one that exists |
| `dialogsWaiting()` | How many dialogs have been asked for whose `answer` has not yet run |

Each call puts up the system's own panel and returns at once. `answer`, a `DialogResult -> unit`,
runs once, at the start of a later frame, with one of:

| `DialogResult` | |
| --- | --- |
| `Chosen(paths)` | The paths chosen, a `Vector[string]` never empty. A saved file's path need not exist yet |
| `Cancelled` | The user dismissed the panel |
| `Failed(message)` | The dialog could not be shown, or failed while up, in SDL's words |

```avin
val images = [FileFilter("Images", "png;jpg"), FileFilter("Everything", "*")]
openFile(opened, filters = images)

opened(r: DialogResult) = r match
  Chosen(paths) -> load(paths(0))
  Cancelled -> ()
  Failed(m) -> status.set(m)
```

A `FileFilter(name, pattern)` is what the user reads and the extensions it allows, separated by
semicolons with no dots, or `"*"` for everything. Filters are advisory: a platform may ignore them,
or let the user step round them, so a chosen path is never known to match. `location` is a folder
when it ends in a separator, and otherwise a folder and a name to start from.

The answer is delivered by the frame loop at the start of a frame, just after the work other
threads have posted and before the tree is built again, so it runs on the main thread, as inbox
handlers and posted work do, and what it writes to the interface's state is built in that frame;
when the loop ends, `run` delivers what has landed before it returns. A dialog is asked for on the
main thread: in `tree`, a control's callback, posted work or another dialog's answer. The
running window is passed to SDL, so on macOS the panel is a sheet on it and the window goes on
drawing; asked for with no window running, macOS runs the panel modally and the call returns only
once the user is done. `tests/dialogs` checks every call with no display by naming a dialog driver
that does not exist, which SDL answers with `Failed`.

## Drawing with no window

syslui's **recording canvas** lays a tree out against a fixed font, eight points a byte and sixteen
a line by default, and writes down every operation instead of drawing it:

| Function | |
| --- | --- |
| `recorder(charW = 8, lineH = 16, size = 16.0)` | A new recording canvas, which is also the pointer a test presses |
| `render(v, c, at)` | Lays `v` out in the `Rect` `at` and draws it on `c` |
| `c.dump()` | What was drawn, one operation a line |
| `c.point(x, y, down)`, `c.release(x, y)` | Moves the pointer, held or not, and lets it go; a press and a release in one control is a tap |
| `c.key(p)`, `c.keyUp(k)` | Presses a key, heard at the next `render` by the view that has the keyboard, and lets it up. On a canvas that has been told of a `keyUp` before, a key pressed again with none between is one held down |
| `c.takeFocus(id)`, `c.focusNext()`, `c.focusPrevious()`, `c.focus()` | Gives the keyboard to a view, moves it as Tab would, and answers the `id` of the view that has it, 0 for none |
| `snapshot(v, c, at)` | A `Snapshot` of what `v` puts on screen: `len()`, `dump()`, `toJson()`, and `clickPoint(key)`, where to tap a control's name or its reference `@n`, or a `Missed` saying why there is nowhere (`Unknown`, `Duplicate`, `Covered`) |
| `tap(v, key, at)` | Draws `v` in `at` on a new canvas and taps the control `key` names, at the centre of what of it is shown, drawing a frame while the pointer is held so a slider moves to it |

A key no control on screen answers to, and a name two controls share, are `Err(Missed(…))`:

```text
Unknown: nothing on screen is called 'nothing'
```

### Testing an interface without a screen

A program that builds its interface with a function can check it in `avin test`, with no window and no
display. `tap` presses a control by the name `named` gave it, and a `snapshot`'s `dump()` says what is on
screen, a line for each thing:

```avin
import dev.avinlang.ui.{IntSignal, Rect, View, button, column, intSignal, recorder, snapshot, tap, text}

counter(count: IntSignal) -> View =
  column([text(s"${count.read()}"), button("Add one", () -> count.set(count.read() + 1)).named("add")], 16)

private val Screen = Rect(0, 0, 360, 240)

@test("tapping the button adds one to the count on screen")
addsOne()
  val count = intSignal(0)
  assertEq(tap(counter(count), "add", Screen).isOk, true)
  assertEq(count.read(), 1)
  assertEq(snapshot(counter(count), recorder(), Screen).dump().contains("text \"1\""), true)
```

`render` on a `recorder()` followed by `c.dump()` gives the drawing itself, its colours and places
included. The recording canvas has a font of its own, so the widths it answers are not the window's.

The canvas takes keys too, and says where the keyboard is. A key is heard by the next `render`:

```avin
@test("Tab goes from the name to the button, and Enter saves")
tabThenEnter()
  var saved = false
  val form = column([textField(stringSignal(""), 1), button("Save", () -> saved = true, id = 2)])
  val c = recorder()
  render(form, c, Screen)
  c.takeFocus(1)
  c.focusNext()
  render(form, c, Screen)
  assertEq(c.focus(), 2)
  c.key(Press(Key.Enter, false, false, false, false))
  render(form, c, Screen)
  assertEq(saved, true)
```

A test of `onKey`, which is the window's, runs the window's loop.

The loop runs without a display too, on SDL's dummy video driver, which draws every frame and shows none.
The environment variable `SDL_VIDEO_DRIVER` asks for it, and `saveFrame` then writes a frame to look at:

```sh
SDL_VIDEO_DRIVER=dummy avin test
SDL_VIDEO_DRIVER=dummy avin run examples/counter -- counter.png
```

A picture written this way is one pixel to a point, and one from a window on a display has that display's
own density. The dummy driver knows no light or dark setting, so `Theme.system()` is the light theme
under it.

## Components and state

An interface is a function of the program's state, built again whenever that state changes. The
state is held in **`State[T]`**, an Avin object holding a value of any type, made by `state(v)`:

| Member | |
| --- | --- |
| `get()` | The value |
| `set(v)` | Replaces it; one write, which the frame loop builds again after |
| `update(f)` | `set(f(get()))` |

A set is one write whatever it writes, the same value included, so nothing else is called after
one. A state of a reference holds the reference: changing the object in place is no write.

```text
import dev.avinlang.ui.{View, button, column, component, root, text}

counter(step: int) -> View = component c ->
  val count = c.state(0)
  column([text(s"${count.get()}"), button(s"Add $step", () -> count.update(n -> n + step))])
```

### Components

A **component** is a function building a view, whose body is written `component c -> …`: the
body is given the component's **`Scope`**, which keeps values from one build to the next. Its props
are its function's parameters, read afresh on every build.

| Scope member | |
| --- | --- |
| `c.state(init)` | A `State` holding `init` on the component's first build, the same state on every build after; `init` is by-name, evaluated only then |
| `c.remember(make)` | Any value, made by the by-name `make` on the first build and kept |
| `c.derived(f)` | The value of a [derived](#derived-values) `f`, kept across builds |

A scope answers by order: the component's *n*th request on every build is the same value. A request
for another type than the last build's in that place, or a request made after the build, from a
callback the build left behind, stops the program:

```text
avin: trap: a component asked for the values it keeps in a different order
            from its last build
avin: trap: a component's scope was asked for a value outside the
            component's build
```

**`root(body)`** answers the function a frame loop calls for its tree, `app(title, root(screen),
ground)`: each call is one **build**, and every component built during it is in the root's tree. A
component is found again on the next build by its **place** among the components its parent builds
without a key, the first, the second, and so on; **`keyed(key) c -> …`** finds it by its key, a
`string` or an `int` (an `int` key and its decimal string are one key), wherever among its parent's
components it is built. A list reordered keeps its keyed components' state; unkeyed, the state stays
in its place, and a component that disappears from before another gives that one its state.
Components nest: each keeps its own inside its parent's, and separate roots keep separate trees.

**A component the build of its parent leaves out is gone**, with everything it kept and every
component inside it: a component shown again after a build without it starts afresh. A component
built in a tab's body is built during the build, and is one place whichever tab shows it.

Two components built under one parent with one key, a component built while no root is building,
and a root built inside its own build each stop the program:

```text
avin: trap: two components built under one parent have the key 'x'
avin: trap: a component was built outside the build of a root
avin: trap: a root was built again inside its own build
```

A root built inside a component's build is a tree of its own, and is fine.

### Controls over state

Every control that holds a value has an overload taking a `State` in place of a signal:
`switch`, `checkbox`, `radio`, `radioGroup`, `slider` over a `State[int]` or a `State[real]`,
`textField`, `textArea`, `tabs` and `scroll`. It reads and writes the state's own signal,
`State.signal(s)`, which is made from the state's value on the first call and is from then on
where the value lives: a control's write is the state's value at once, with no build in between,
and a set is the signal's write. There is one value, so no write echoes back, and either way a
change is one write.

```text
val done = state(false)
checkbox(done, "Done")              // a tap flips `done`
done.set(true)                      // the next build shows it checked
```

### Derived values

`derived(f)` is a `Derived[T]` whose `get()` computes `f` when first asked, and again only after
something has been written since: a state's set, a signal's write, an `invalidate()`. Otherwise it
answers the value it kept. Derived values may read other derived values. A write `f` itself makes is part of
computing the value, so `get()` does not compute it again for that one, though the tree is built again.

### Threads

The interface runs on the thread that called `run`, and its state belongs to that thread. A
`State`, a `Derived` and a `Scope` are mutable, so none is [sendable](https://avinlang.dev/spec/threads/#what-is-shared),
and a closure for another thread cannot capture one:

```text
error: what is passed for `body` of `spawn` may use only sendable values from around it, but it uses `count`, a `State[int]`, whose field `held` is a `var`; make it a `val`
```

Another thread changes the interface by handing the main thread something to do, and the main
thread does it at the start of a frame. An **inbox** takes messages: `inbox(handle)`, made on the
main thread, is an `Inbox[T, R]` whose handler `handle: (T) -> R` runs on the main thread with the
interface's state in reach, and an inbox is sendable, so threads are handed it:

| Function | |
| --- | --- |
| `inbox(handle)` | An `Inbox[T, R]` whose messages `handle` handles on the main thread; `T` and `R` are sendable |
| `box.send(m)` | Queues `m` and answers at once a `Future[R]` of the handler's answer |
| `box.ask(m)` | Queues `m` and waits for the handler's answer |
| `post(work)` | Queues the `@sendable () -> unit` `work` to run on the main thread, and returns at once |
| `handlePosted()` | Runs every message and piece of work waiting, on the main thread, and answers how many |

```text
import avin.threads.{sleep, spawn}
import avin.time.millis
import dev.avinlang.ui.{inbox, state}

val ticks = state(0)
val tick = inbox((n: int) -> ticks.set(n))
spawn(() ->
  for n in 1 .. 10
    sleep(millis(100))
    tick.ask(n))
```

- **Everything runs on the main thread, in the order it was sent.** Messages to every inbox and
  posted work wait in one queue, so what one thread sends and posts runs in the order it did them,
  whichever inboxes they went to, and a send happens before its handling. Among many senders each
  thread's order is kept.
- **A sleeping window is woken for it at once**, wherever the loop is on its way to sleep.
- **The frame loop runs what is waiting at the start of every frame**, before it decides whether to
  build the tree again, so a state the work sets is built in that same frame. `run` runs what is still waiting
  once more when the loop ends. A program with no window, a test among them, calls
  `handlePosted()` itself.
- **Then it runs the threads pinned to the main thread.** A handler that has to wait, for a worker's
  result, a future or an ask, starts a [thread pinned to the main
  thread](https://avinlang.dev/spec/threads/#pinned-to-the-main-thread) with `spawnOnMain`, which parks while it waits
  rather than holding the frame, and carries on on the main thread with the interface's state in
  reach:

  ```text
  button("Load", () ->
    spawnOnMain(() ->
      shown.set("loading")
      shown.set(spawn(() -> fetch(url)).join())))
  ```

  `handlePosted` runs the messages and posted work waiting, then each pinned thread ready by then,
  in the order they became ready (`runMainThreads`), and answers how many it ran of both. A pinned
  thread that a message or posted work makes ready runs in the same call; one that another pinned
  thread makes ready runs at the next, as work that work posts does. A sleeping
  window is woken for a pinned thread that becomes ready, and sleeps while they all wait. A pinned thread
  still parked when `run` returns stays parked, and runs again whenever the main thread next runs
  them, in a later `run`, a `handlePosted` or a wait of its own.
- **What the work sends or posts waits for the next frame.** `handlePosted` runs only what was
  waiting when it was called, so work that posts itself again runs once a frame rather than holding
  the frame for ever.
- **`invalidate`, `redraw`, `focus`, `focusNone`, `focusNext`, `focusPrevious`, `saveFrame`, `setTitle`
  and `stop` may be called on any thread.** Called on another than the main thread, each but `redraw` is
  posted, and takes effect in its turn: a thread that calls `saveFrame(file)` and then `stop()` gets its
  file. `setTitle` then answers whether a window is running, and `stop` ends the loop running at the
  time of the call, never a later one.
- **An ask parks.** A lightweight thread waiting in `ask`, or in `await` on what `send` answered,
  frees its worker until the main thread has handled the message; a pinned thread parks too, until
  the frame that handles it. An ask in the main thread's own code, which would wait for itself,
  stops the program:

  ```text
  avin: trap: an inbox was asked from the main thread, which would wait for
              itself to handle the message
  ```

  A send or a post from the main thread, from a handler too, is queued like any other.
- **Only the main thread makes an inbox, handles what is waiting and runs a window**, and only its
  own code runs a window: a pinned thread makes an inbox and handles what is waiting, but `run` on a
  pinned thread stops the program, since the frames that would run the pinned threads would be its
  own. Each reaches
  the main thread's own state, so code for another thread that does one of them is refused where it
  is compiled, as reaching any module-level mutable state is:

  ```text
  error: what is passed for `body` of `spawn` may run on another thread, which shares the program's module-level state, but through `handlePosted` → `handleOne` it reaches `handlers`, a module-level value holding a `Map[int, () -> unit]`, which is mutable; an immutable copy (`toMap`) is sendable
  ```

- **A message, an answer and posted work cross threads, so each is sendable**; a handler is not,
  since it stays on the main thread, and may capture a `State`. An inbox lasts as long as the
  program. When `main` returns the program ends, as it always does: work still waiting is never
  run, and a thread parked on an ask does not hold the program open.

## What is not bound

- Overlays (`popover`, `modal`, `menu_bar`), tables, selection, the theme-picked
  modifiers `ground(pick)` and `outline(pick)`, `on_change` on `radio`, `radio_group`, `slider` and `tabs`,
  a field's `on_blur`, a button's `enabled` and `button_with`, the SDL events
  other than keys, the wheel and the close request (the pointer, drops), the application's own
  `on_frame`, `on_pause` and `on_resume`, a wake at a time or for a file descriptor (`rest_for`, `watch`),
  the GPU device and the control socket; each is bound when
  something needs it.
- A highlighter written in Avin: an Avin class cannot yet implement a Sysl trait, so a `LineHighlighter`
  comes only from Sysl.

## Examples

`examples/` holds four programs with a window, each a package depending on this one:
`examples/viewer`, pages drawn pixel by pixel, zoomed, scrolled and turned, whose first comment says what to
look at to see that they are sharp;
`examples/counter`, a count and a button; `examples/ticker`, a count another thread drives through
an inbox; and `examples/todo`, a list of things to do built from keyed components. `avin run
examples/counter` opens the window; given a file name, each writes a frame to that PNG file and
stops.

## Tests

`avin test` runs the package's tests with no display: trees are drawn on the recording canvas,
and the tests of the frame loop ask SDL for its dummy video driver, which shows nothing; those of
`onKey`, `onWheel` and `onQuit` push SDL's own key, wheel, click and quit events onto its queue. They ask in the program,
which SDL refuses where the environment names a driver, so run them with `SDL_VIDEO_DRIVER` unset. A test
that prints compares what it said with `tests/expected/<name>.out`.

## License

ISC; see `LICENSE`.
