# NetRender - network distributed rendering

NetRender turns several Mandelbulber instances into one render farm: a **server**
(the machine that started the job and displays the final picture) recruits
**clients**, ships them the full scene definition plus textures, and collects
finished work back over plain TCP. The implementation lives in
`src/netrender.{hpp,cpp}` (facade `cNetRender`, global `gNetRender` created in
`main.cpp`), `src/netrender_server.*`, `src/netrender_client.*` (class
`CNetRenderClient`), `src/netrender_transport.*` (message protocol), and
`src/netrender_file_sender.*` / `src/netrender_file_receiver.*` (image-file
transfer for animations). All statements below were verified in these sources.

## Architecture

- One singleton `cNetRender` holds both a server and a client object; exactly one
  role is active at a time (`IsServer()` / `IsClient()` /
  `netRenderDeviceType_UNKNOWN` after deletion). `Block()/Release()` is a simple
  in-use flag so a render job can claim the netrender channel (`cRenderJob::Init`).
- The facade exposes slots that are connected with Qt signals to the render loop -
  e.g. `cRenderJob` emits `SendNetRenderJob` -> `cNetRender::SetCurrentJob`,
  and `cRenderer` connects `sendRenderedLines` / `NewLinesArrived` /
  `SendToDoList` / `AckReceived` (see `ConnectNetRenderSignalsSlots` in
  `src/render_job.cpp`). This keeps rendering code free of socket handling.
- Status machine per side (`netRenderStatus`): `DISABLED(0) READY(1) WORKING(2)
  NEW(3) CONNECTING(4) ERROR(5)`; the dock colours/labels it via
  `GetStatusText()/GetStatusColor()`. Clients start as NEW, become READY once
  they reported their worker count, WORKING while rendering.

## Transport protocol (`netrender_transport.*`)

- Pure TCP (`QTcpServer`/`QTcpSocket`), default port **5555**; the server listens
  on `QHostAddress::Any`. No TLS, no authentication (see Limitations).
- Message framing (`SendData`/`ReceiveData` comment block):
  `command(qint32) | id(qint32) | size(qint32) | payload | crc(quint16)`;
  empty messages omit payload+CRC. Payloads are **LZO-compressed**
  (`lzoCompress/lzoUncompress`) and protected by a `qChecksum` CRC; a mismatch is
  logged ("crc error") and the message is dropped.
- `id` is the render-job nonce: the server picks `qint32 renderId = rand()` per
  job (`cRenderJob::InitNetRender`), and both sides ignore messages whose id
  differs from the current `actualId` (prevents stale jobs from being applied).
- Version handshake: on connect the server sends `VERSION` with
  `cNetRenderTransport::version()` (= `1000L * MANDELBULBER_VERSION`) and its
  host name; the client accepts only the same **major** version
  (`CompareMajorVersion` compares `version/10`), otherwise it answers `BAD` and
  stays disconnected.

### Command set

| Id | Direction | Name | Payload / effect |
| --- | --- | --- | --- |
| 1 | S->C | `VERSION` | program version + server name (sets `GetServerName()`). |
| 2 | C->S | `WORKER` | CPU core count (`clientWorkerCount`) and client name; marks READY; re-sends current job if one is active (late join). |
| 3 | S->C | `RENDER` | list of already-done line numbers (still-image work list). |
| 4 | C->S | `DATA` | rendered lines: per line, number + raw `sAllImageData` byte blob. |
| 5 | C->S | `BAD` | version mismatch notification. |
| 6 | S->C | `JOB` | full scene settings + embedded textures; receiving it starts rendering on the client. |
| 7 | S->C | `STOP` | terminate current rendering (`StopAllClients`). |
| 8 | C->S | `STATUS` | status update from client. |
| 9 | S->C | `SETUP` | job id + starting line numbers assigned to this client. |
| 10 | S->C | `ACK` | acknowledgment that previous `DATA`/file chunk arrived; gates further sends. Not empty = the image file could not be saved. |
| 11 | S->C | `KICK_AND_KILL` | client calls `QApplication::quit()` (operator escape hatch). |
| 12 | S->C | `ASK_STATUS` | poll; client replies with `STATUS`. |
| 13/14 | S->C | `ANIM_KEY` / `ANIM_FLIGHT` | keyframe/flight animation job with settings, starts `cKeyframeAnimation`/`cFlightAnimation` (also in noGui via `cHeadless`). |
| 15/16 | C->S | `SEND_FILE_HEADER` / `SEND_FILE_DATA` | rendered image file transfer (1 MB chunks). |
| 17 | C->S | `REQ_FILE` | ask the server for a file (texture/animation frame); reply is `SEND_REQ_FILE`(18). |
| 18 | S->C | `SEND_REQ_FILE` | whole file content (or size -1 on failure). |
| 19 | C->S | `FRAME_DONE` | animation frame confirmed done (frame index + todo list size). |
| 20 | S->C | `FRAMES_TODO` | dynamic assignment of the next frame numbers. |

## How a scene is distributed

### Still images (line-based, CPU renderer)

`cRenderJob::InitNetRender()` runs on the server before the job executes:
it draws a new random render id, then splits the image **horizontally**:
`workersCount = local threads + sum(client worker counts)`; each local and remote
worker gets a starting line `i * imageHeight / workersCount`. Per client, the list
of starting positions is sent with `SETUP`, and the whole job with `JOB`.

- `JOB` payload = settings serialized with `cSettings` in
  `cSettings::formatNetRender` mode + the list of used texture files
  (`CreateListOfUsedTextures()`: materials' textures, background/envmap/lightmap,
  animation files) with their bytes inlined; unreadable textures are logged
  ("Cannot send texture using NetRender") and skipped. A subset of *application*
  settings is transferred too (`listOfAppSettingToTransfer`: `opencl_mode`,
  image-channel enable/quality/postfix flags, jpeg/png options, zbuffer display
  settings, etc.).
- The client decodes settings into `gPar`/`gParFractal` (`ProcessRequestJob`),
  syncs the UI (or runs `cHeadless` when `--nogui`), and starts a normal local
  render with `cRenderingConfiguration::EnableNetRender()`.
- During rendering the client periodically sends newly finished scanlines
  (`DATA` via `cRenderer::sendRenderedLines`) - one `sAllImageData` record per
  pixel (float colour, 16-bit alpha, z, colour, opacity) - and waits for `ACK`
  before sending more. On arrival the server merges them into its own image
  (`NewLinesArrived` -> `cRenderer::NewLinesArrived` marks scheduler lines done),
  which is why **clients never re-render lines the server already has**: the
  server pushes the current done-line list with `RENDER` on connect.
- The server's scheduler treats received lines specially (`LINE_DONE_BY_SERVER`
  id), and on client disconnect the server simply continues with its own
  scheduler; `StopAllClients` is sent when the server finishes.

### Animations (file-based)

For keyframe/flight animations the split is per **frame**, not per line:
`SetCurrentAnimation` sends settings in `formatFullText` mode; clients announce
`FRAME_DONE`, the server replies with `FRAMES_TODO` batches (dynamic scheduling
so fast machines take more frames). Rendered frame files are transferred
chunk-wise: client's `cNetRenderFileSender` queues each saved image file
(`AddFileToSender` slot), sends header (size, relative name, `DIR[...]` prefix
for per-frame image-channel folders) then 1 MB `SEND_FILE_DATA` chunks after every
`ACK`. Server's `cNetRenderFileReceiver` reassembles under the per-user netrender
cache folder (`systemDirectories.GetNetrenderFolder()`) and moves completed files
into the animation output directory (`anim_keyframe_dir` / `anim_flight_dir`,
selected via `SetDestinationDirParameter`). Since PR #1174 `ReceiveHeader()`
validates both the `DIR[...]` folder and the file name with `IsPlainPathComponent()`
(rejects empty, `.`, `..`, anything containing `/` or `\`): a peer cannot steer the
written file outside the destination folder (path traversal); rejected transfers
are logged via `qCritical()` and dropped, while legitimate senders always pass
(single-component names from `QFileInfo::fileName()` plus one-level channel folder).
Covered by the `Test::netRenderFileNameTraversal()` testcase. Textures that animation frames need
are fetched on demand with `REQ_FILE` (cached under the MD4 hash of name+frame in
the same cache folder, `GetFileFromNetRender`). `WaitForClientsFinished` /
`WaitForFilesSent` (60 s progress-reset timeouts) and `IsReceivingFiles()` ensure
nothing is lost before the server exits (used in headless mode).

**When a frame counts as rendered**: only after all its images are saved in the output folder.
`FRAME_DONE` comes before the images and does not tell their number, so the server follows every
client with `cNetRenderFrameTracker` (`netrender_transport.*`): the images are sent one after
another, therefore a frame is complete when the images of the next frame start to arrive or when the
client reports `READY`. Frames of a client which has disconnected, whose image could not be saved or
which it has not rendered go back to the list (`FramesReturned` -> `reservedFrames`), and the server
renders them or gives them to another client. The same happens to frames of the server itself when
their files are missing after saving (`ServerFrameNotSaved`); the animation ends with an error when
61 savings in a row failed (with pauses of a second). When the server cannot write a part of an image, the
`ACK` contains a number (it is empty otherwise, older clients ignore the content). The client keeps
its file until the last chunk is acknowledged and sends it again from the beginning, up to 3 times.
A header with file size 0 means that the client could not read the image. Unfinished transfers
belong to `sClient::connectionId`, because the index of a client changes when another one
disconnects. Test cases: `netRenderFileNotSaved`, `netRenderFramesOfClient`,
`netRenderFileDestination`.

**Stopping and restarting an animation while clients are connected**: a stop also reaches the
clients when the server is only waiting for them in `WaitForClientsFinished`. `SETUP` with the
new render id clears the file queue of the client, because files of the previous job are not
acknowledged anymore. A new job waits in `cNetRender::BeginAnimationJob()` until the previous
one has ended, and is dropped when it was stopped or replaced meanwhile. The number of the job
(`IsAnimationJobCurrent()`) is checked again before a frame is rendered, saved and confirmed, because
the renderer resets the stop flags; so a job stopped while its settings are decoded renders nothing.

### Client startup and modes

- GUI: connect via the **Rendering engine dock** (`qt/dock_rendering_engine.cpp`):
  mode combo (Client/Server), remote address/port fields, Start server / Stop
  server / Connect / Disconnect buttons; the dock shows the client table (Name,
  Host, CPUs, Status, Items done) and a per-row trash button issuing
  `KickAndKillClient`. `gNetRender` status changes update the labels via signals.
- CLI (`src/command_line_interface.*`): `--server [-p port]` starts a headless
  server (`gNetRender->SetServer`, waits for clients, then renders queued jobs);
  `--client HOST[:port]` / `-H` connects a headless client; `gPar` netrender
  parameters are honoured so `--nogui` clients work unattended
  (`cHeadless::slotNetRender`).
- There is **no** role gate for the renderer: nothing forces `opencl_enabled=false` on a
  client. The only app setting that crosses the wire is `opencl_mode`
  (`cNetRenderServer::listOfAppSettingToTransfer`, `src/netrender_server.hpp`), while
  `opencl_enabled` is a `paramApp` (default `false`, `src/initparameters.cpp`) and stays
  local to each machine. Clients therefore render distributed stills on CPU (see
  [calculation modes](02-calculation-modes.md)) only *by default*: a client that happens
  to have OpenCL switched on takes the GPU branch in `cRenderJob::RenderJobThreadFunction()`
  and never registers the line-sharing signals - the unresolved failure of issue #531.

## Configuration parameters

| Parameter | Default | Meaning |
| --- | --- | --- |
| `netrender_mode` | `netRenderModeServer` | app setting for the dock combo (0=client, 1=server UI mode). |
| `netrender_server_local_port` | 5555 | TCP port the server binds (`QHostAddress::Any`). |
| `netrender_client_remote_address` | localhost | server host the client dials. |
| `netrender_client_remote_port` | 5555 | port override for the client. |
| `limit_CPU_cores` | cpu count | how many line-workers the local side contributes to the split (and what a client reports as `WORKER` count). |

## Limitations and security

- **No authentication or encryption**: any host that can reach port 5555 can
  register as a client or connect as a server peer; a malicious server can make a
  client quit (`KICK_AND_KILL`) or overwrite its scene settings via `JOB`. Use it
  on trusted networks only. Hardened spots: received animation file names
  are checked so they cannot escape the destination folder (PR #1174, see
  Animations above), the client-side scheduler range-checks every line number
  pushed by a peer before using it as an array index (PR #1185, `IsLineInRange` in
  `src/scheduler.cpp`), and the length of each received line blob is validated
  before it is copied into the image (PR #1192: `cNetRenderServer::ProcessRequestData()`
  stops parsing a `DATA` message when a declared `lineLength` does not fit in the rest
  of the payload, and `cRenderer::NewLinesArrived()` drops a message whose blob list
  differs from the line-number list or whose any blob is shorter than
  `width * sizeof(sAllImageData)`; covered by `Test::netRenderLineDataSize`;
  without these checks a one-pixel blob was read as a whole scanline, leaking server
  heap memory into the rendered image) - scene settings and textures sent by a
  malicious *server* are still trusted as-is.
- Integrity is limited to a 16-bit checksum per message and the major-version
  gate; mismatched builds refuse to work together.
- Still-image distribution is CPU/line-based only; OpenCL clients render whole
  frames of animations but do not share still-image scanlines.
- Textures and settings travel inline in one message; very large texture sets
  inflate the `JOB` payload, and a missing texture file on the server only logs a
  warning, producing a different image on clients that expect it.
- A client that disconnects mid-render simply loses its unfinished lines; the
  server's scheduler reclaims them. The netrender cache folder on the server
  accumulates received frame files.

## See also

- [Rendering pipeline](01-pipeline.md),
  [Calculation modes](02-calculation-modes.md)
- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md),
  [Code architecture](../01-overview/02-code-architecture.md),
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md),
  [Fract file format](../02-parameters-and-files/02-fract-file-format.md),
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)
- [Keyframes](../08-animation/01-keyframes.md), [Flights](../08-animation/02-flights.md)
- [Main window](../09-interface/01-main-window.md), [Docks](../09-interface/02-docks.md),
  [Preferences](../09-interface/05-preferences.md)
