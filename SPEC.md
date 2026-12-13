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
- Run natively on Linux Wayland. Use real window alpha for translucent surfaces
  so Hyprland can apply blur. Keep text and ink legible with blur disabled and
  provide an opaque fallback.
- Ship a native Windows ARM64 application built with MSVC. Support pen pressure,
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
- Clamp the viewport origin and box positions at zero. Clip ink at the top and
  left edges. A pen that leaves the canvas and returns must leave a gap between
  the exit and re-entry points. Avoid a line dragged along the boundary.
- Pan with a finger and pinch around the gesture centre. Keep the world point
  under the zoom anchor stable wherever the origin and extent permit. Support
  mouse and keyboard navigation on desktops without touch.
- Click with the text tool to create a box. Allow moving it and resizing its
  positive width. Height follows the wrapped text, images and equations. Boxes
  may overlap. Paint later boxes above earlier ones and ink above the text layer.
  The text tool can edit through ink. The eraser affects only ink.
- Typing, resizing, moving or deleting a box acts on that box alone. Even ink
  drawn directly over a word stays at its world position when the word moves.

**Proposed defaults for review** — Use a 64-unit margin and a 480-unit initial
box width. Retain the largest extent reached during an open session to avoid
scroll jumps after erasing. Recompute it from content and the viewport on reopen.

## Pen and touch

| Situation | Required behaviour |
| --- | --- |
| Pen touches down | Show a dot immediately. Vary width with pressure and lightly smooth the path as samples arrive. Use a stable width on devices without pressure. |
| Pen moves or lifts | Draw continuously, preserve the final endpoint and capture available tilt. Keep raw samples for later brush improvements. |
| Pen enters proximity | Cancel any active touch navigation at its current transform. Suppress touch until the pen leaves proximity. |
| Hover events are unreliable | Apply the same suppression from pen-down through pen-up. |
| Touch resumes | Ignore contacts held through suppression until lifted. Require a fresh touch to start navigation. Fingers never draw. |
| User picks a toolbar tool | Keep that choice active across strokes until the user changes it. |
| Pen is inverted or the eraser barrel button is held | Temporarily erase where supported. Restore the selected tool when the override ends. Ignore hover for destructive actions. |
| Input is interrupted | End capture, clear transient tool state and require fresh contact. Preserve completed work. |

Milestone 1 (M1) erases every stroke touched by an eraser sweep, including dots.
One undo restores the entire sweep. **Partial-stroke erasing is a required later
milestone.** It must preserve the visible portions on both sides of each cut,
including their widths, with one-step undo. Keep whole-stroke mode available.
Prediction and tilt-shaped brushes are possible later improvements.

## Markdown, math and links

Edit ordinary Markdown in each box with a live preview. Keep the source editable
when preview fails. A future WYSIWYG editor must use the same document and files.

- Support GitHub Flavored Markdown, including tables, task lists and strikethrough.
  Pasting an image or attaching a file creates a relative reference under `assets/`.
- Render `$inline$` equations at the text baseline and `$$block$$` equations on
  their own line. Support multiline display math. Show the source of an invalid
  equation locally so the rest of the note remains usable.
- Resolve `[[Note]]` within the notebook and show incoming links as backlinks.
  The proposed rule uses a unique exact title or an explicit `[[Section/Note]]`
  path relative to the notebook. Omit the `.fabnote` suffix. Offer choices for
  duplicate titles and mark missing targets as unresolved. Re-evaluate links
  after a rename or move without rewriting the author's Markdown.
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

Use UTF-8 Markdown. Each box begins with a standalone, unindented HTML comment
containing the token `fabnote-box` and one JSON object on a single line.
The Markdown body runs up to the next marker outside a code fence or end of file.
For readability, the writer inserts one empty line after each marker and one
line break between a box body and the next marker. The reader consumes these
separators when present. Any additional whitespace belongs to the body. The last
body extends to end of file, preserving its final newline if present.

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
original file and the user's edits available for repair or saving a copy.

### Ink and attachments

`ink.json` holds ordered strokes with stable IDs, brush settings and world-space
samples including pressure and optional tilt. The proposed versioned layout is
in [Architecture](ARCHITECTURE.md#ink-data-and-editing). A new note has an empty
stroke list and an `assets/` directory. Keep attachments as ordinary files and
use portable relative paths. Show a placeholder for a missing attachment.

### Saving and external changes

Autosave edited files and provide explicit Save. Show pending changes, successful
local saves and failures. Wait for pending saves on close or let the user choose
how to handle unsaved work. Each file must be written to a temporary sibling and
atomically renamed into place. A note can receive files at different times.

Reload clean files after external edits. If the same file has unsaved local edits,
preserve both versions and offer to save a copy or explicitly reload from disk.
Treat temporarily missing or unreadable files as unavailable. Never replace them
with empty content during recovery. OneDrive and Google Drive handle transport.
FabNote must work without an account, a network connection or a central database.
