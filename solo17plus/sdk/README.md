# MC-8 R17 Plus · App Center SDK

App Center runs offline, declarative MC-8 tools. Each package is one plain-text file that selects a built-in view, configures it and declares which shared services it may use. The runtime accepts five view types. It never runs native instructions, terminal commands or scripts from a package.

## Try the included example

1. In System Center, open Files with F2. Select Import and choose `sdk/examples/length.mca`.
2. Select the R17 badge, then **App Center**. You can also open it from the F7 Workbench. Under Available, choose **Length**. Newly imported packages appear after the four included examples. Use Next if needed.
3. Select the **Deny** switch beside **Save text reports** to change it to **Allow**. Choose Install and then Run app.
4. Choose +10. The converter displays 10 metres and 1,000 centimetres. Select Save report to create a guest text file. Find it at the root of Files.
5. Select Save disk to keep the installation and report across restarts.

## Build an MCA2 app

From Home open App Center and choose **New app**. Select Convert, Curve, M14 scope, Disk usage or M14 delta. Click any editable field and enter the new value. Click the two limits to cycle them. Create package writes a new numbered file under `packages/` and selects it for review. Installation is a separate step.

Select an app and click **Remix** to prefill the wizard and increase its version. Change the package ID to create a separate app. Use Save disk to keep changes. F2 can export .mca files to another PC.

MCA2 uses the MCA1 fields below with a different magic word and two additional final fields. The first sets a maximum of 0 to 16 reports per launch. Use zero exactly when report writing is absent from permissions. The second sets an odd graph sample limit from 11 to 101. Relaunching an app resets its per-launch budget. The operating system also enforces its shared file budget. Reports need a separate Allow grant and a click per file.

```text
MCA2|velocity|1|Speed|scale|report|m per sec|km per hour|18|5|0|4|31
MCA2|delta|1|Signal delta|diff|m14+report|1|51
```

The MCA2-only **diff** view reads the selected channel minus the next channel on the same node. The last channel wraps to channel zero. Both scope and diff accept m14 or m14+report. Earlier m13 names remain valid. The plot shows the freshest available raw samples. The runtime limits each view to the chosen service and offers no arbitrary code loading.

## Write a compatible MCA1 package

Use an ASCII editor. Save a single line under a lowercase filename ending in `.mca`. The maximum line length is 240 printable ASCII bytes. A final LF or CRLF is accepted. Separate fields with a vertical bar. Whitespace inside a field is literal. There is no escaping.

```text
MCA1|id|version|title|kind|permissions|input|output|a|b|c
```

| Field | Accepted values |
| --- | --- |
| id | 1 to 24 lowercase letters, digits, hyphens or underscores |
| version | Integer from 1 through 999999. Increase this number when updating an app. |
| title | 1 to 26 printable characters |
| kind | scale, curve, scope or usage |
| permissions | As specified for the view below |
| input and output | Labels of 1 to 16 characters each for scale and curve |
| a, b, c | Integers between −9999 and 9999 for scale and curve |

For **scale**, the output is `x × a / b + c`. A zero divisor is rejected. The display truncates to three decimal places. For **curve**, the output is `a × x² + b × x + c`. Inputs range from −500 through 500. An MCA1 graph spans 50 integer steps on each side of the input. MCA1 limits reports to 16 per launch. Choose `none` or `report` for permissions.

For **scope** and **usage**, end the package after permissions. Scope shows up to 101 M14 samples for a selectable node and channel. Choose `m13` or `m13+report`. Usage displays storage totals and a capacity graph. Choose `storage` or `storage+report`.

## Permissions and versions

All requested permissions begin denied. The report capability enables the Save report button. A click creates a fresh report file. The capability cannot edit existing files. The scope and usage views require the matching read grant to run. Usage receives totals only. Select an installed app to change its permissions, then choose Apply.

Installations are independent copies stored at `apps18/<id>.app` on the guest drive. To update, import a package with the same ID and a higher version, check the source and permissions, and select Update. The package ID identifies the update target and does not verify the publisher. Downgrades and equal versions are blocked. Removing an app requires confirmation. The source and reports remain. Save disk commits changes.

## Developer checks

The package validator and renderer live in `guest/store18.inc`. After building Solo on Linux, run `python3 -B test/store18.py` from the source directory to exercise installation, granting permissions, opening an app, writing a report, updating, uninstalling and rejecting an invalid package. Tests use temporary guest disks.

Run `python3 -B test/studio19.py` to exercise the MCA2 wizard, edit and update workflow, permission checks, plot validation and report limits.
