the_connector_chat
==================

A simple ANSI MFC chat client for Microsoft Visual C++ 6.0 and Windows 98.
The project remains in the original VC6 .dsw/.dsp format. Open
the_connector_chat.dsw in Visual C++ 6.0 and build Win32 Release or Win32 Debug.
No newer Visual Studio project format or compiler is required.

The original MDI document/view structure is retained. Each chat view contains
editable connection settings, a read-only plain-text transcript, a multiline
message box, Send, and New chat. There are no chat save or print commands.

Build and guest runtime
-----------------------

The project retains shared MFC and the original /MD (Release) and /MDd (Debug)
runtime settings. A Release deployment needs the matching VC6 MFC42.DLL and
MSVCRT.DLL runtime. Use the normal VC6 redistribution setup; do not replace
Windows system DLLs with versions from a modern development machine.
Debug builds require the VC6 debug runtime and are for development, not
redistribution. Networking uses WinINet (WININET.DLL), available with the
Windows 98 Internet Explorer components. No modern SDK, browser control,
Python, Node, or third-party JSON library is required in the guest.

Run The Connector on the modern host
-----------------------------------

Follow .skill/the_connector/skill.md to install and configure The Connector
on the host. Its modern provider HTTPS connections and provider credentials
stay on the host. The Windows 98 client calls the host gateway over HTTP;
do not put upstream API keys on the guest.

From The Connector repository, after its backend environment is installed:

  run_backend.bat --host 0.0.0.0 --port 8130

The launcher can choose the next free port. Use the port it prints, or add
--strict-port to fail if 8130 is busy. Permit the guest connection through
the host firewall. The gateway has no inbound API authentication; restrict
its network exposure to the intended host/VM connection.

The initial configuration library is empty. The client default model name
connector-demo does not create a model automatically. On the modern host,
run these commands from this MFC project directory with a current curl.exe
(substitute the actual printed port if different):

  curl.exe --fail-with-body -sS -H "Content-Type: application/json" --data-binary @examples/connector-demo-config.json http://127.0.0.1:8130/api/configs
  curl.exe --fail-with-body -sS http://127.0.0.1:8130/v1/models

The example saves and activates connector-demo using mock/mock-assistant.
Mock replies are deterministic connectivity fixtures, not real AI reasoning.
Repeating creation returns HTTP 409 if that model_id already exists; inspect
the model list and reuse it, or update its library record on the host.

For real AI replies, save and activate a real provider routing configuration
in The Connector and set the client Model ID to its model_id from /v1/models.
The library model_id can differ from the underlying provider's model name.
Configure real provider credentials in The Connector's host environment.

Use the chat in Windows 98
--------------------------

The initial values follow .skill/the_vm_access/readme.txt:

  URL:      http://10.0.2.2:8130/v1/chat/completions
  Model ID: connector-demo

10.0.2.2 is the supplied VM host address. If your VM uses different networking,
enter its reachable host IP/hostname and actual gateway port. Do not enter
0.0.0.0 as a client address. The URL is the full completion endpoint, including
/v1/chat/completions. Connection settings are saved under
HKEY_CURRENT_USER\Software\The Connector\the_connector_chat\Connection
as Endpoint and Model, and restored when the application starts again.

Type a message and click Send, or press Ctrl+Enter in the message box.
Enter inserts a newline. Tab moves keyboard focus between controls.
New chat clears that view's transcript and conversation context. Settings
can be edited while idle. The window remains responsive during requests;
each view sends one request at a time. Closing a view while a request is
running releases the view safely; its worker may finish after closure.

Replies are displayed as literal plain text. Markdown, HTML, and code fences
remain text. JSON string escapes and UTF-8 are decoded, and line endings are
adapted for the Windows edit control. The UI uses the guest's ANSI code page:
unsupported characters may become '?' or a best-fit approximation. Conversion
changes detected by a UTF-8 round trip are reported. Fonts may further limit
available glyphs. Full Unicode display is not available on this ANSI Windows
98 client.

Protocol and limits
-------------------

The client posts UTF-8 JSON with Content-Type: application/json:

  {"model":"connector-demo","stream":false,
   "messages":[{"role":"user","content":"Hello"}]}

The complete accepted user/assistant conversation is sent each turn because
The Connector completion API is sessionless. The client extracts the JSON
string at choices[0].message.content and displays it. It does not render the
JSON envelope. HTTP errors and malformed/unsupported replies are shown as
errors. This text client does not execute tool calls or support streaming.

The conservative limits suit Windows 98 standard edit controls:

  Message input:       4,096 ANSI bytes.
  Visible transcript: 30,000 ANSI bytes; oldest whole visible entries are
                      removed with a notice. This does not trim API context.
  Individual reply:   28,000 ANSI bytes; larger replies are rejected rather
                      than displayed partially.
  Request/history:    128 KiB of serialized UTF-8 JSON; start New chat when
                      the conversation no longer fits.
  HTTP response:      1 MiB.
  HTTP timeouts:      15 seconds to connect; 120 seconds to send or receive.

Timeouts apply to network operations, not a guaranteed total request duration.

Validation
----------

From this project directory, create .build and run the portable parser tests
with a modern host g++:

  g++ -std=c++98 -Wall -Wextra -pedantic -I. ChatProtocol.cpp tests/chat_protocol_tests.cpp -o .build/chat_protocol_tests.exe
  .build\chat_protocol_tests.exe

For optional host HTTP checks, use a modern Visual Studio Developer Command
Prompt with the MFC component installed. Build the separate console harness:

  mkdir .build\http-smoke
  cl /nologo /EHsc /MD /D_AFXDLL /D_MBCS /DWINVER=0x0601 /D_WIN32_WINNT=0x0601 /D_AFX_NO_DAO_SUPPORT /I. /Fo.build\http-smoke\ /Fe.build\http-smoke\http_chat_tests.exe tests\http_chat_tests.cpp HttpChatClient.cpp ChatProtocol.cpp
  python tests/run_http_chat_tests.py .build/http-smoke/http_chat_tests.exe

The Python runner starts a disposable local fixture server and checks the
actual WinINet client without contacting a provider. The modern-only harness
overrides WINVER/_WIN32_WINNT and disables DAO solely for host testing; these
flags do not change the VC6 .dsp or the Windows 98 application target.

tests/chat_view_tests.cpp is a separate modern MFC console harness linking the
real chat view, document, and frames, with its own test CWinApp instead of
the_connector_chat.cpp. Run it with tests/run_chat_view_tests.py <harness.exe>.
The main frame stays hidden; settings use a unique key under
HKCU\Software\The Connector Chat Tests which is removed after the test. Local
fixtures verify sending, literal replies, conversation context, failure/retry,
New chat, and closing during a delayed reply. This remains host validation;
the VC6 build and Windows 98 VM checks below are authoritative.

Host parser/HTTP checks and modern MFC builds are partial validation; they do
not prove that the MFC project compiles in VC6 or runs correctly on Windows 98.

Before deployment, build in VC6 on the VM and check:

  1. Start the host gateway, create the mock model, and confirm /v1/models.
  2. Send a message, then a follow-up, and verify readable plain-text replies.
  3. Send multiline text, quotes, backslashes, and characters supported by
     the guest code page; check the notice for '?' or approximated characters.
  4. Check Ctrl+Enter, Enter, Tab, New chat, resizing, and setting persistence.
  5. Use a nonexistent model, stop the backend, and test an unreachable URL;
     verify clear errors and that the window remains responsive.
  6. Close a chat and exit the application during an in-flight request.
  7. Verify the input, transcript, reply, and conversation limits with long
     text before relying on the client for extended conversations.

Skill references
----------------

  .skill/the_connector/skill.md   Gateway setup, routing library, API contract.
  .skill/the_vm_access/readme.txt VM host URL convention and configurability.
