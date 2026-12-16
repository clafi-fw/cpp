---
name: making-ui
description: Apply ClaFi UI conventions when building or reviewing interfaces, including messages that name files or folders or report platform errors.
---

# Making UI

## File and folder links

When a UI message names a file or folder, make its path clickable with
`AppContext::fileLink`. Clicking the path opens the file or folder it names.

If the target is missing, show the full path. Make the deepest existing folder in that path
clickable and leave the remaining text plain.

## Tooltips and clipped text

Show clipped text only once. If a rich tooltip already displays the full text in its
caption or body, suppress the automatic overflow hint for that text. Keep the overflow
hint for any clipped field the tooltip does not show in full.

Use the framework's `overTextAnswer` for clipped fields. Let the shared tooltip code
check the displayed text, including changes that arrive after the initial hover.

## Messages

Always show an error icon with messages that begin with "Could not", "Couldn't" or "Couldn’t".
Use `MessageIcon::Error` for dialogs, bars and notices. For inline text and context messages,
start the text with `Icons::messageText(MessageIcon::Error, ...)` and append any links and
details. If the control already supplies the error icon, leave the text undecorated.

For a message about the whole window, pass the form's content to `ContextMessage::show`.
This centers the message over the window. For a message about a particular control, pass that
control so the message appears beside it.

## Platform errors

Capture the original platform error as soon as an operation fails, before cleanup or another
call can overwrite it. Carry it through any background work to the UI.

Tell the user which operation failed and show the platform's own error message. Include its
error category and numeric code when available, for example `Access is denied. (system 5)`.
