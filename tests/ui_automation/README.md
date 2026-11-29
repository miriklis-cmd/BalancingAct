# UI tests (WinUI app, out of process)

These tests drive the real, running WinUI app through Windows UI Automation (FlaUI). They are a safety net for things the
unit tests cannot see: typing into boxes, tab switching, what is on screen.

Status: written 2026-11-29 (v0.25.3) without a .NET SDK on Claude's side; **4/4 pass on v0.25.6** (Jack, 2026-11-29).
The tests bring the app to the front themselves, so you can run them from a terminal that covers it. If a lookup fails they
write `ui_dump.txt` next to the test dll (every element UI Automation can see).

## Run

1. Build and start the WinUI app (F5 in Visual Studio, or from the Start menu). Open a sheet if you like - the tests never
   change data: they only type in the three summary Filter boxes and clear them again.
2. In a terminal: `cd tests\ui_automation` then `dotnet test`
3. Do not touch the keyboard or mouse until it finishes (about 40 seconds): the tests send real key presses. A tab that is not showing has no controls in the UI Automation tree, so a test must click a tab before it reads that tab's controls.

## Adding tests
Every control the tests use has `AutomationProperties.AutomationId` equal to its `x:Name` in `MainWindow.xaml` (tab labels
are `TabText0..3`). Add the id to the XAML first, then find it with `Find("Id")`.

Not part of `run_tests.bat` (needs a running app and a desktop session).
