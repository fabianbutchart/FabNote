# FabNote product specification

Review draft · [System design](ARCHITECTURE.md) · [Delivery plan](MILESTONES.md)

FabNote is a native desktop notebook for typing Markdown, writing with a pen and
following links between notes. A student can sketch a diagram beside a derivation,
revise the text above it and find the diagram in exactly the same place. The note
also opens as readable files in an ordinary folder.

## Desktop experience

- Use a clean, dark-first Qt 6 interface inspired by GNOME and Adwaita. Give the
  canvas most of the window, with a collapsible notebook tree and a compact tool
  strip showing the active tool. Keep keyboard focus and selection visible.
- Run natively on Linux Wayland. Use real per-pixel window alpha on translucent
  Wayland surfaces (never global window opacity) so Hyprland can apply blur.
  Keep text and ink legible with blur disabled and provide an opaque fallback.
- Ship a native Windows ARM64 application built with MSVC using opaque native
  Direct3D windows (no layered translucent window chrome). Support pen pressure,
  tilt capture, touch navigation and palm rejection on capable hardware.
- Let the user open a notebook folder, browse sections, create and reopen notes,
  edit offline and follow links in either direction. Local files determine what
  appears in the tree. A sync client can transport them between machines.

## Canvas and text

The top-left corner is always `(0, 0)`. World units are logical pixels at 100%
zoom. Coordinates may be fractional. Positive x goes right and positive y goes
down. Zoom and display scaling never change saved coordinates.

- Start with at least the visible area. Grow the right and bottom edges
  independently as a box, image or stroke approaches them. Include the full
  painted extent and a small margin. A live pen stroke can extend the canvas.
- Clamp the viewport origin and box positions at zero. Visually clip ink at the
  top and left edges (`x >= 0`, `y >= 0`). A pen that leaves the canvas and
  returns must never drag a line along the boundary (visual clipping in M1a;
  exact geometric interval clipping via `visibleSpans` in M4).
- Pan with a finger and pinch around the gesture centre with zoom clamped to
  `0.25`–`8.0` (25%–800%). Keep the world point under the zoom anchor stable
  wherever the origin and extent permit. Support mouse and keyboard navigation
  on desktops without touch.
- Click with the text tool to create a box. Allow moving it and resizing its
  positive width. Height follows the wrapped text, images and equations. Boxes
  may overlap; source order defines their stacking order and focusing a box
  never reorders `content.md`. Paint later boxes above earlier ones and
  committed ink above unfocused boxes. While a single box is actively focused
  for editing, its transparent-background editor sits above ink so native
  keyboard and IME input stays crisp; releasing focus returns the box beneath
  ink. The text tool can click through ink to focus a box. The eraser affects
  only ink.
- Typing, resizing, moving or deleting a box acts on that box alone. Even ink
  drawn directly over a word stays at its world position when the word moves.

**Proposed defaults for review** — Use a 64-unit margin and a 480-unit initial
box width. Retain the largest content-driven extent reached during an open
session to avoid scroll jumps after erasing, without letting zoom-out ratchet
empty space into the session extent. Recompute it from content and the viewport
on reopen.

## Pen and touch

| Situation | Required behaviour |
| --- | --- |
| Pen touches down | Show a dot immediately. Vary width with pressure and lightly smooth the path as samples arrive. Use a stable width on devices without pressure. |
| Pen moves or lifts | Draw continuously, preserve the final endpoint and capture available tilt. Keep raw samples for later brush improvements. |
| Pen enters proximity | Cancel any active touch navigation at its current transform. Suppress touch until the pen leaves proximity or the window/application loses focus or pointer focus. |
| Hover events are unreliable | Apply the same suppression from pen-down through pen-up. |
| Touch resumes | Ignore contacts held through suppression until lifted. Require a fresh touch to start navigation. Fingers never draw. |
| User picks a toolbar tool | Keep that choice active across strokes until the user changes it. |
| Pen is inverted or the eraser barrel button is held | Temporarily erase where supported (inverted stylus or configured stylus barrel button, isolated from mouse right-click). Restore the selected tool when the override ends. Ignore hover for destructive actions. |
| Input is interrupted | End capture, clear transient tool state and require fresh contact. Preserve completed work. |

Milestone 1a (M1a) erases every stroke touched by an eraser sweep, including
dots. One undo restores the entire sweep. **Partial-stroke erasing is a required
later milestone (M4).** It must preserve the visible portions on both sides of
each cut, including their evaluated curves and widths, with one-step undo. Keep
whole-stroke mode available. Prediction and tilt-shaped brushes are possible
later improvements.

## Markdown, math and links

Edit ordinary Markdown in each box with a live preview. Keep the source editable
when preview fails. A future WYSIWYG editor must use the same document and files.

- Support GitHub Flavored Markdown, including tables, task lists and strikethrough.
  Pasting an image or attaching a file creates a relative reference under `assets/`
  using a lowercase ASCII collision-resistant filename.
- Render `$inline$` equations at the text baseline and `$$block$$` equations on
  their own line. Follow Pandoc/GFM inline `$` boundaries so ordinary currency
  (e.g. `$5` and `$10`) remains plain text. Support multiline display math. Show
  the source of an invalid equation locally so the rest of the note remains usable.
- Resolve `[[Note]]` within the notebook and show incoming links as backlinks.
  Match using case-folding lookup across unique titles or explicit
  `[[Section/Note]]` paths relative to the notebook (preferring exact-case
  matches when present). Omit the `.fabnote` suffix. Offer choices for duplicate
  or case-colliding titles and mark missing targets as unresolved. Re-evaluate
  links after a rename or move without rewriting the author's Markdown.
- Treat escaped delimiters, inline code and fenced code as literal. Links inside
  equations do not create graph edges. Unmatched delimiters remain editable text.

## On-disk contract

Each note is a directory. For example, a notebook named Physics can contain
the following files.

```text
Physics/
  Mechanics/
    Momentum.fabnote/
      content.md
      ink.json
      assets/
        collision.png
```

### Text boxes in `content.md`

Use UTF-8 Markdown, accepting both LF (`\n`) and CRLF (`\r\n`) on read and
normalising writes to LF (`\n`). Each box begins with a standalone, unindented
HTML comment containing the token `fabnote-box` and one JSON object on a single
line. The Markdown body runs up to the next marker outside a CommonMark fenced
code block or end of file. For readability and exact round-tripping, the writer
emits one empty line (`\n\n`) after each marker and one empty line (`\n\n`)
between a box body and the next marker. On read, after each marker's line break
the reader consumes one blank separator line when present, and before each
subsequent marker it consumes the preceding line break plus one blank separator
line when present. Any additional whitespace belongs to the body. The last body
extends to end of file, preserving its final newline if present.

```markdown
<!-- fabnote-box {"id":"b1","x":120,"y":80,"width":480} -->

# Momentum

For a particle, $p = mv$. See [[Mechanics/Impulse]].

<!-- fabnote-box {"id":"b2","x":680.5,"y":80,"width":320} -->

![Collision diagram](assets/collision.png)
```

| Field | Contract |
| --- | --- |
| `id` | Stable, nonempty string unique within the note. Keep it through moves, edits and saves. Assign a new ID to a copy. |
| `x`, `y` | Finite JSON numbers ≥ 0 locating the top-left corner in world units. |
| `width` | Finite JSON number > 0 in world units. Derive height during layout. |

Interpret a marker-free file, including an empty file, as one box at the origin
with the default width. Preserve any nonblank text before the first marker as
an implicit first box. Assign IDs to implicit boxes when first saved by FabNote.
Keep source order, body whitespace and unknown metadata fields on round trip.
An exact marker line is reserved outside fences. Use a fenced example to display
one literally.

If metadata is malformed, coordinates are invalid, IDs collide or a save would
change box boundaries on reparse, show a recoverable format error. Keep the
original file and the user's edits available for repair or saving a copy. While
the actively focused box contains an unclosed code fence, defer the autosave
format-error banner so typing is not interrupted, but warn explicitly on manual
Save or Close.

### Ink and attachments

`ink.json` holds ordered strokes with stable IDs, brush settings, compact raw
world-space samples (including pressure and optional tilt) and optional visible
cut spans with end-cap metadata. The proposed versioned layout is in
[Architecture](ARCHITECTURE.md#ink-data-and-editing). A note created by FabNote
immediately initialises `content.md`, `ink.json` (with an empty stroke list) and
an `assets/` directory. Keep attachments as ordinary files under lowercase ASCII
collision-resistant names and use portable relative paths. Show a placeholder
for a missing attachment.

### Saving and external changes

Autosave edited files and provide explicit Save. Show pending changes, successful
local saves and failures. Wait for pending saves on close or let the user choose
how to handle unsaved work. Each file must be written to a temporary sibling and
atomically renamed into place. A note can receive files at different times.

Reload clean files after external edits. If the same file has unsaved local edits,
preserve both versions and offer to save a copy or explicitly reload from disk.
If an existing `.fabnote/` directory opened from disk is missing `content.md` or
`ink.json`, treat the missing layer as read-only (`awaiting sync`) and never
replace it with empty content unless the user explicitly chooses to create an
empty layer. OneDrive and Google Drive handle transport. FabNote must work
without an account, a network connection or a central database.
