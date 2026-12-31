# Provider SDK example

From the repository root, build and start the independent counter service.

```sh
cmake -S sdk/provider-example -B build/sdk
cmake --build build/sdk -j4
./build/sdk/akpt-example-provider
```

Review example.json and copy it to the providers directory under
`${XDG_CONFIG_HOME:-$HOME/.config}/akpt`. Create that directory if necessary.
Use **Refresh providers** in Studio if the directory was missing at startup.
Import examples/provider-counter.json with an empty new-ID box, review the
buttons, save, and add example.counter as a Widget in a running panel.
The count starts at zero. Studio shows a read-only preview. Use the running
panel to increment or reset the counter. Stop the service with Ctrl+C and
remove its manifest to revoke registration.

To check reconnection, leave the widget visible and restart the example
service. The panel should resume displaying the current value. The
[virtual KWin test](../../docs/ARCHITECTURE.md#testing) exercises this
with a temporary registration on a private session bus.

## Provider1 contract

The sample owns org.akpt.Provider.Example at /Provider on the session bus.
Implement org.akpt.Provider1 with these members.

| Member | Contract |
| --- | --- |
| Snapshot() → string | JSON object under 65,536 characters. Return current values keyed by field ID. |
| Invoke(string action, string argument) | No return payload. Validate the action and argument inside the service. |
| Changed() | Optional signal requesting a fresh snapshot. |

Version 1 manifests declare an ext.* ID, service under org.akpt.Provider.*,
optional name, fields object mapping field IDs to display types and units, and
an actions array of allowed IDs. Existing unversioned manifests use version 1.
Panel Studio uses the manifest name as the provider label. An optional
`fieldDescriptions` object maps field IDs to human-readable descriptions.
Use a numeric type such as `number (%)` for progress indicators.
Field descriptions guide the editor.
The client limits manifests to 16 KiB and action arguments to 1,024 characters.
It requests snapshots asynchronously, coalesces pending updates, times out
after 1.2 seconds and polls every two seconds for recovery and older services.
Invocation acceptance means the request was dispatched. A service failure
can still arrive asynchronously.

To create a provider, copy this directory, choose a unique manifest ID and
service name, and update both registration and Snapshot/Invoke. Build only
the provider and restart it to test changes. Saving the manifest updates
registration. The integration test is `ctest --test-dir build -R provider.bus -V`.

Run only trusted providers. Each provider runs with its account’s filesystem
and session privileges. The manifest limits AKPT’s outgoing calls. Providers
must authorize requests from every client on the session bus.

## Registration and lifecycle

Copying a reviewed manifest to the user's providers directory authorizes
AKPT to contact that independently installed service. Existing registrations
stay enabled. Studio's **Library → Manage → Extensions** lists the service,
source path, fields, actions and availability. Disable a provider to drop
its snapshot and stop AKPT requests across watching processes. The marker
`.disabled-<id>` survives restarts. Enabling resumes discovery. Stop the
external process separately when needed. No widget or manifest starts a
process. Duplicate IDs and unsupported API versions are inactive.

An optional `argumentTypes` object maps action IDs to `none`, `boolean`,
`integer` or `string`. The wire argument remains a string. Booleans use
true or false, integers use canonical decimal signed 32-bit text and none
requires the empty string. Omitted types default to string. Validate values
again in the service. The example's set action accepts 0 through 100.
Studio generates the argument control from this metadata.

Set `eventDriven` to true if the service emits Changed after updates.
Healthy event-driven registrations skip periodic snapshot requests.
Legacy or unavailable providers retain a two-second refresh. Owner changes
invalidate earlier requests and trigger reconnection. Field values declared
as string, boolean or number are filtered by JSON type. Other field labels
remain descriptive. Missing data uses the widget fallback.
