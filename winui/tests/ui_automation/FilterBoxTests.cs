using FlaUI.Core;
using FlaUI.Core.AutomationElements;
using FlaUI.Core.Input;
using FlaUI.Core.WindowsAPI;
using FlaUI.UIA3;
using Microsoft.VisualStudio.TestTools.UnitTesting;

namespace FishBalance.UiTests;

// These attach to a Fish Balance Manager (WinUI) window that is ALREADY RUNNING - start it first (F5 or from Start).
// They only type into the three summary Filter boxes and switch tabs: nothing is added, edited or saved, and the filter
// is cleared at the end of each test. Do not touch the keyboard or mouse while they run (they send real key presses).
[TestClass]
public class FilterBoxTests
{
    static UIA3Automation? _auto;
    static Application? _app;
    static Window? _win;

    [ClassInitialize]
    public static void Attach(TestContext _)
    {
        _auto = new UIA3Automation();
        var proc = System.Diagnostics.Process.GetProcessesByName("FishBalanceWinUI").FirstOrDefault();
        Assert.IsNotNull(proc, "Start the WinUI app first (process FishBalanceWinUI not found).");
        _app = Application.Attach(proc);
        _win = _app.GetMainWindow(_auto);
        Assert.IsNotNull(_win, "Could not find the app's main window.");
    }

    [ClassCleanup]
    public static void Detach() { _auto?.Dispose(); }

    static AutomationElement Find(string id)
    {
        AutomationElement? e = null;
        for (int i = 0; i < 10 && e == null; i++)   // a page that was just shown needs a moment to appear in the UIA tree
        {
            e = _win!.FindFirstDescendant(cf => cf.ByAutomationId(id));
            if (e == null) Thread.Sleep(300);
        }
        if (e == null)
            DumpTree($"Find({id}) failed");
        Assert.IsNotNull(e, $"AutomationId '{id}' not found - see ui_dump.txt next to the test dll (is this the 0.25.3+ build?)");
        return e!;
    }

    // Writes every element that has an AutomationId or a Name to ui_dump.txt, so a failed lookup can be diagnosed.
    static void DumpTree(string why)
    {
        try
        {
            var sb = new System.Text.StringBuilder();
            sb.AppendLine($"=== {why} at {DateTime.Now:T} ===");
            foreach (var el in _win!.FindAllDescendants())
            {
                string id = el.AutomationId ?? "", name = el.Name ?? "";
                if (id.Length == 0 && name.Length == 0) continue;
                string offscreen = el.Properties.IsOffscreen.ValueOrDefault ? " OFFSCREEN" : "";
                sb.AppendLine($"{el.ControlType,-14} id='{id}' name='{(name.Length > 50 ? name[..50] : name)}'{offscreen}");
            }
            File.AppendAllText(Path.Combine(AppContext.BaseDirectory, "ui_dump.txt"), sb.ToString());
        }
        catch (Exception ex) { File.AppendAllText(Path.Combine(AppContext.BaseDirectory, "ui_dump.txt"), "dump failed: " + ex.Message + "\n"); }
    }

    static readonly (int Tab, string Id)[] Boxes = { (1, "OvFilterBox"), (2, "BkFilterBox"), (3, "SpFilterBox") };

    static string TextOf(string id) => Find(id).AsTextBox().Text ?? "";

    static void ShowTab(int index)
    {
        // Mouse clicks land on whatever is on top of the screen. The terminal running dotnet test often covers the app,
        // so bring the app to the front first (a covered app also drops its controls out of the UIA tree).
        _win!.SetForeground();
        Thread.Sleep(200);
        Find($"TabText{index}").Click();
        Thread.Sleep(600);
        if (index == 1 || index == 2 || index == 3)
        {
            string box = index == 1 ? "OvFilterBox" : index == 2 ? "BkFilterBox" : "SpFilterBox";
            if (_win!.FindFirstDescendant(cf => cf.ByAutomationId(box)) == null)
                DumpTree($"after clicking TabText{index}: {box} not visible");
        }
    }

    static void SetFilterBySlowTyping(string boxId, string text)
    {
        _win!.SetForeground();
        var box = Find(boxId);
        box.Focus();
        Keyboard.TypeSimultaneously(VirtualKeyShort.CONTROL, VirtualKeyShort.KEY_A); // select any old text
        Keyboard.Type(VirtualKeyShort.DELETE);
        Thread.Sleep(300);
        foreach (char c in text)
        {
            Keyboard.Type(c);       // one key at a time, like a person
            Thread.Sleep(120);
        }
        Thread.Sleep(600);          // let WinUI's late TextChanged events (the 0.25.0 bug) arrive
    }

    static void ClearAll()
    {
        ShowTab(1);
        var box = Find("OvFilterBox");
        box.Focus();
        Keyboard.TypeSimultaneously(VirtualKeyShort.CONTROL, VirtualKeyShort.KEY_A);
        Keyboard.Type(VirtualKeyShort.DELETE);
        Thread.Sleep(500);
    }

    [TestMethod]
    [DataRow(1, "OvFilterBox")]
    [DataRow(2, "BkFilterBox")]
    [DataRow(3, "SpFilterBox")]
    public void TypingKeepsEveryCharacter_AndOtherBoxesFollow(int tab, string boxId)
    {
        try
        {
            ShowTab(tab);
            const string typed = "gummy shark";
            SetFilterBySlowTyping(boxId, typed);

            Assert.AreEqual(typed, TextOf(boxId), "the box you typed in lost or reordered characters");
            // Only the visible tab's controls are in the UIA tree, so visit each tab to read its box.
            foreach (var (t, other) in Boxes)
            {
                ShowTab(t);
                Assert.AreEqual(typed, TextOf(other), $"{other} did not follow the shared filter");
            }
        }
        finally { try { ClearAll(); } catch { /* keep the original failure */ } }
    }

    [TestMethod]
    public void ClearingOneBoxClearsAll()
    {
        ShowTab(2);
        SetFilterBySlowTyping("BkFilterBox", "abc");
        ClearAll();
        foreach (var (t, id) in Boxes)
        {
            ShowTab(t);
            Assert.AreEqual("", TextOf(id), $"{id} still has text after clearing");
        }
    }
}
