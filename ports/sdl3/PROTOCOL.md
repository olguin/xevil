# XEvil SDL3 remote display protocol

Protocol version 2 transports display windows and input for one authoritative
XEvil 1.5 host. Clients never deserialize or simulate gameplay entities.

All integers below are unsigned 32-bit values in network byte order. Strings
are a byte length followed by that many bytes, with no terminator; the parser
caps strings at 1024 bytes. Each TCP message starts with its byte length,
including a four-byte kind but excluding the length field itself. Packet length
must be between four bytes and 9 MiB. Partial reads/writes are supported.

| Kind | Direction | Payload |
|---|---|---|
| 1 Hello | Client to host | Version, token string, requested remote slot |
| 2 Welcome | Host to client | Version, assigned logical display index |
| 3 Frame | Host to client | Window ID, visibility, width, height, title string, optional compressed pixels |
| 4 Input | Client to host | Window ID, event type, code, modifier bits, x, y |

A requested slot of `0xffffffff` selects any available remote slot. Explicit
slots are zero-based indexes of the host's `--remote-players` reservation;
`--remote-slot 0` consistently requests its first remote Human/display. A busy
or unavailable requested slot is rejected. The display index returned in
Welcome is the host's internal logical display index, not the remote slot number.
Pairing must complete within five seconds. Version/token failure closes the
connection; clients should report disconnection, not assume it means gameplay
elimination. Authentication is connection scoped; reconnecting creates a fresh
parser/output queue and releases pending/held input from the prior connection.

Visibility is zero for hidden, one for shown, and two for destroyed. Hidden or
destroyed frames contain no pixels. A shown frame contains a zlib stream of
`width * height * 4` canonical RGBA bytes, rows from top to bottom with no padding.
Dimensions are nonzero, at most 2048 per axis, and at most 2,097,152 total pixels.
The client validates decompressed size before presenting. Window IDs are
monotonic host process IDs; they are never pointer values or actor IDs. Destroyed
windows are removed on clients, keeping dialog/reset churn from accumulating
native windows indefinitely.

Input event types are 2 key down, 3 key up, 4 mouse button down, 100 auxiliary
window close, and 101 focus lost. Key codes are SDL3 scancodes; mouse codes are
1 left, 2 middle, 3 right. Modifiers use SDL3 key modifier bits. Pointer coordinates
are in the unscaled top-level window; host hit testing selects the original Ui
child panel/arena. Close/focus events have code zero. Unknown scancodes are not
sent. Events must name a window assigned to that connection's display. Obsolete
input for a legitimately owned window that has since closed is discarded;
cross-display or unknown window IDs are rejected.

Each peer has bounded input/output buffers and read/write work. The output queue
is capped at 18 MiB. New frames replace obsolete unsent frames of the same
window; a partially sent packet must finish so framing remains valid. Reliable
control messages are not dropped. Input is capped at 2048 messages per host poll
and logical event queues at 16384 events. Slow clients therefore lose display
updates rather than stopping the simulation. The current implementation sends
complete compressed frames, not tile deltas or video-codec streams.

TCP supplies ordering; no entity rollback, lockstep synchronization, or gameplay
snapshot format is used. The protocol is designed for trusted LAN/direct
connections and does not encrypt the token or frame stream. Real TCP/LAN
acceptance is pending outside the execution sandbox; codec and routing fixtures
are described in `IMPLEMENTATION-STATUS.md` and `tests/loopback.py`.
