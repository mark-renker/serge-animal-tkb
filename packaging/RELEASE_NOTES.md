**v2.0.2: VCV Rack-style cable handling.**
- **Drag a patched input** to pick up its most recent cable. Drop it on another input to
  move it, or on empty panel to delete it; repeat to remove stacked cables newest-first.
- **Drag an output** to add a new cable (outputs fan out).
- **⌘/Ctrl-drag a patched output** to move its newest cable's output end; **⌘/Ctrl-drag a
  patched input** to stack another cable on it.
- **Right-click a jack** for a menu: remove the most recent cable, a specific one, or all.
- Cables keep their colour when other cables are added or removed. Jack tooltips describe
  the gestures.

**Downloads: no compiling needed.** See the full guide in
[packaging/INSTALL.md](https://github.com/mark-renker/serge-animal-tkb/blob/main/packaging/INSTALL.md).

- **macOS (Apple Silicon + Intel, macOS 11+):** `SergeAnimalTKB-v2-…-macOS.pkg`. It installs
  the AU, VST3 and standalone app. It isn't notarized: on first open use
  *System Settings → Privacy & Security → Open Anyway* (macOS 15+) or right-click → *Open* (macOS 11–14).
- **Original v1 (macOS):** `SergeAnimalTKB-v1-…-macOS.pkg`. It installs alongside v2.
- **Windows 10/11 (x64):** `SergeAnimalTKB-v2-…-Windows-x64.zip`. Copy the `.vst3` folder to
  `C:\Program Files\Common Files\VST3\`.
