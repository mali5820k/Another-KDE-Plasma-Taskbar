# Provider SDK example

From the repository root, build and start the independent counter service.

```sh
cmake -S sdk/provider-example -B build/sdk
cmake --build build/sdk -j4
./build/sdk/akpt-example-provider
```

Review example.json and copy it to the providers directory under
`${XDG_CONFIG_HOME:-$HOME/.config}/akpt`. Create that directory if necessary.
Use **Reload providers** in Studio if the directory was missing at startup.
Import examples/provider-counter.json with an empty new-ID box, review the
buttons, save, and add example.counter as a Widget in a running panel.
The count starts at zero. Increment and reset work in the panel. Preview
displays data but does not dispatch actions. Stop the process with Ctrl+C
and remove its manifest to revoke registration.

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
Field descriptions guide the editor. They do not provide runtime type enforcement.
The client limits manifests to 16 KiB and action arguments to 1,024 characters.
It requests snapshots asynchronously, coalesces pending updates, times out
after 1.2 seconds and polls every two seconds for recovery and older services.
Invocation acceptance means the request was dispatched. A service failure
can still arrive asynchronously.

To create a provider, copy this directory, choose a unique manifest ID and
service name, and update both registration and Snapshot/Invoke. Build only
the provider and restart it to test changes. Saving the manifest updates
registration. The integration test is `ctest --test-dir build -R provider.bus -V`.

Run only trusted providers. Process separation does not restrict filesystem
or session privileges. The manifest limits AKPT's outgoing calls. Other
session clients may still call the provider, which must enforce its own
authorization. AKPT does not start executables from widget JSON.
