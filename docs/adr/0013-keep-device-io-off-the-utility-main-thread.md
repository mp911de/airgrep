---
status: accepted
---
# Keep device I/O off the Utility main thread

Serialize requests on a connection's own thread. The main thread owns display calls. A blocked serial write or a disconnect waiting for an outstanding request must leave the interface responsive. New pending writes for the same settings key and new GNSS injections replace older pending values. Preserve the order of target mute commands.

Identify the device by serial number. A failed bus listing says nothing about whether the device left. A display library owns one view and stays loaded. Bind it to the active session so an older dismantled panel cannot stop a later connection. Run display updates in common run-loop modes so a menu or window drag does not freeze them.

Let the firmware edit console input and own its command history. The demo speaks the same terminal protocol. Keep output when a window closes and release the port. Follow the cursor until the user scrolls away, resume on typing or scrolling to the end, and preserve the window's rows and columns when the font changes. Hold incoming updates during mouse selection so text stays selectable.

Bound terminal control sequences even if a device sends no terminator. The remote connection owns its task loop as its last member, so destruction stops the loop before destroying the objects its tasks access. Use the host day for time-only device reports unless the caller supplies the day. Use the host clock until GNSS supplies UTC.

Open the console with Control+L to request a prompt without executing a command. An overlay scroller preserves the rightmost columns. A terminal clear preserves scrollback and a cursor-width query must be answered for the device line editor. Keep the data window on TextKit 1 so selection extends while AppKit tracks the mouse. Only offer the connection window when a conversation exists. Simulator brightness controls follow the emulated panel's capabilities.
