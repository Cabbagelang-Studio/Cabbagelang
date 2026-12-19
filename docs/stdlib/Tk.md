# `cbg/Tk.cbg`

Import with `import "Tk";`.

A thin wrapper over Tcl/Tk 8.6 for building small GUIs: one Tcl interpreter per process, Tk widgets created by evaluating Tcl scripts, and an event loop driven from Cabbagelang. All C access goes through `Unsafe.syscall_C`; there are no native bindings and no `libffi` closures.

## Setup

The library loads Tcl and Tk at run time, so every program that imports `Tk` needs the two shared libraries reachable from the executable:

| Platform | Libraries | Where they come from |
|---|---|---|
| Windows | `tcl86.dll`, `tk86.dll` (or the threaded `tcl86t.dll`, `tk86t.dll`) | copy them next to the generated `.exe`; the loader looks there first |
| Linux | `libtcl8.6.so`, `libtk8.6.so` | must be resolvable by `dlopen`, i.e. on the normal library search path or in `LD_LIBRARY_PATH` |

Tcl also needs its script library (`init.tcl`, `tk.tcl`, and the rest), which is separate from the DLLs. Point the two environment variables at the `tcl8.6` and `tk8.6` directories before the program starts; without them `Tcl_Init` and `package require Tk` fail and `init()` returns `false`:

```powershell
$env:TCL_LIBRARY = "D:\MinGW64\opt\lib\tcl8.6"
$env:TK_LIBRARY  = "D:\MinGW64\opt\lib\tk8.6"
```

```bash
export TCL_LIBRARY=/usr/lib/tcl8.6
export TK_LIBRARY=/usr/lib/tk8.6
```

`available()` reports whether the Tcl library can be loaded and an interpreter created; it never throws. `init()` additionally runs `Tcl_Init` and `package require Tk`, and on failure leaves the diagnostic in `error()`.

**Hint: `--dynamic` must be enabled while using this library.**

## API

| Signature | Description |
|---|---|
| `available()` | `true` when the Tcl library loads and `Tcl_CreateInterp` succeeds |
| `init()` | Create the interpreter, run `Tcl_Init`, load Tk; `false` on failure |
| `eval(String script)` | Evaluate a Tcl script; returns the Tcl code (`0` success, `1` error, other codes passed through) |
| `result()` | Result of the last successful `eval` |
| `error()` | Error text of the last failed call |
| `getVar(String name)` / `setVar(String name, String value)` | Read/write a global Tcl variable |
| `pump()` | Run `update`, then drain pending events without blocking (at most 64 per call); returns how many events were handled |
| `mainLoop()` | Blocking `Tk_MainLoop`: returns once the main window `.` is destroyed |
| `close()` | Flush idles, destroy `.`, delete the interpreter |
| `window(String title, int width, int height)` | Set the title and geometry of the main window |
| `widget(String command, String path, String options)` | Create a widget, e.g. `widget("label", ".msg", "-text {hi}")` |
| `after(int ms, String script)` | Schedule a Tcl script after a delay |

`pump()`, `getVar()` and `setVar()` leave `result()` and `error()` untouched; every other call that enters Tcl updates them.

Loading Tk creates the root window `.` right away, so `mainLoop()` blocks even before any widget is packed. Always leave a route that destroys `.` — `after()`, a button command, or a binding — before entering the loop.

## Events and callbacks

Cabbagelang cannot register a Tcl command backed by a native function pointer, so Tk never calls back into `.cbg` code directly. The supported pattern is a one-way handoff through global variables:

1. Tcl side (`-command`, `bind`, or `after`) runs a script that stores its payload in a global variable.
2. Cabbagelang polls with `pump()` and reads the value with `getVar()`.

```cbg
import "IO";
import "Time";
import "Tk";

class Main() {
    static void main() {
        if (!Tk.init()) {
            IO.printLine("tk unavailable: " + Tk.error());
            return;
        }
        Tk.window("Counter", 320, 160);
        Tk.widget("label", ".count", "-text {0} -font {{Microsoft YaHei} 14}");
        Tk.widget("button", ".add", "-text {+1} -command {set clicks [expr {$clicks + 1}]}");
        Tk.eval("set clicks 0; pack .count -pady 16; pack .add");

        long deadline = Time.perfCounterNs() + 5000000000l;
        while (Time.perfCounterNs() < deadline) {
            Tk.pump();
            Tk.eval(".count configure -text $clicks");
            Time.sleep(0.02);
        }
        Tk.close();
    }
}
```

A button press or a timer therefore becomes visible only after the next `pump()`.

## Example

```cbg
import "IO";
import "Tk";

class Main() {
    static void main() {
        if (!Tk.init()) {
            IO.printLine(Tk.error());
            return;
        }
        Tk.window("Cabbagelang × Tk", 380, 200);
        Tk.widget("label", ".hello", "-text {Hello, Cabbage!} -font {{Microsoft YaHei} 14}");
        Tk.widget("button", ".quit", "-text {Quit} -command {destroy .}");
        Tk.eval("pack .hello -pady 22; pack .quit -pady 8");
        Tk.mainLoop();          // returns when the window is destroyed
        Tk.close();
    }
}
```

Font families that contain spaces must be braced twice in Tcl: `-font {{Microsoft YaHei} 12}`. Writing `-font {Microsoft YaHei 12}` makes Tk report `expected integer but got "YaHei"`.

## Known limitations

- **No Cabbagelang callbacks.** Registering a Tcl command that calls `.cbg` code would need a `libffi` closure over a C function pointer; that is out of scope. Use the global-variable protocol above.
- **Destroying `.` ends the Tk application.** `eval("destroy .")` (or `window`-closing scripts) removes every Tk command from the interpreter, so `winfo` and friends stop working; only plain Tcl commands remain. That is also why `close()` deletes the interpreter afterwards.
- **Linux needs a display.** `init()` calls `package require Tk`, which fails under a headless session (`couldn't connect to display`). Without a display `Tk_Init` is never reached, so `tk_smoke` and `tk_eval` report themselves as skipped.
- **Static executables and `dlopen`.** Linking `tcl8.6` dynamically inside a statically linked `.cbg` program can pull a second copy of glibc into the process, so heap pointers must not cross the Tcl boundary in either direction (they never do here — only strings and ints are passed). Prefer a normal dynamic build on Linux.
- **One interpreter, one thread.** `close()` deletes the interpreter; the module keeps no state after that. Tk itself is not thread-safe, so do not call these functions from more than one thread.
- **Options are raw Tcl.** `widget()` concatenates its arguments, so `options` must be balanced Tcl text. Values that come from user input should go through `setVar()` and `$name` substitution instead of being pasted into the script.
