# Veroxin assets

All icons and artwork used by the compiler, the VS Code extension and the desktop integration
live here. The originals are kept in their downloaded form; the PNG variants are derived from
the multi-resolution Windows icons.

| File | Usage |
| --- | --- |
| `icons/veroxin_vex_file_icon.ico` | icon for `.vex` source files (VS Code, file managers, Windows) |
| `icons/veroxin_vexcfg_icon.ico` | icon for `.vexcfg` metadata files (VS Code, file managers, Windows) |
| `icons/veroxin_elephant_mascot.ico` | default icon for built applications, VS Code marketplace icon |
| `source/veroxin_vex_file_icon_transparent.png` | high-resolution source artwork for the `.vex` icon |
| `source/veroxin_elephant_mascot_transparent.png` | high-resolution mascot used in `README.md` |
| `linux/veroxin.xml` | shared-mime-info definition for `.vex` and `.vexcfg` |
| `linux/icons/*/mimetypes/` | hicolor icons shown by GTK/Qt file managers |
| `linux/icons/*/apps/veroxin.png` | hicolor application icon used by generated `.desktop` launchers |

Install the file-manager integration for the current user with `./install.sh 2` (or choose
option 3, the interactive-menu default, to install the compiler as well). On Windows use
`install.bat 2` or `install.bat 3`. Both installers also copy `editors/vscode/` into the VS Code
user extension directory and set `workbench.iconTheme` to **Veroxin Icons**. The previous theme is
saved to `$XDG_CONFIG_HOME/veroxin/vscode-theme-backup.json` on Unix and
`%APPDATA%\veroxin\vscode-theme-backup.json` on Windows; `./uninstall.sh 2` / `uninstall.bat 2`
removes the icons and extension and restores that theme.

Regenerate the PNG variants with ImageMagick after replacing an original icon:

```sh
sizes=(16 24 32 48 64 128 256)
for i in "${!sizes[@]}"; do
  s="${sizes[$i]}"
  magick "assets/icons/veroxin_vex_file_icon.ico[$i]" -strip \
    "assets/linux/icons/${s}x${s}/mimetypes/veroxin-vex-file.png"
  magick "assets/icons/veroxin_vexcfg_icon.ico[$i]" -strip \
    "assets/linux/icons/${s}x${s}/mimetypes/veroxin-vexcfg-file.png"
  magick "assets/icons/veroxin_elephant_mascot.ico[$i]" -strip \
    "assets/linux/icons/${s}x${s}/apps/veroxin.png"
done
magick 'assets/icons/veroxin_vex_file_icon.ico[2]' -strip editors/vscode/icons/veroxin-file.png
magick 'assets/icons/veroxin_vexcfg_icon.ico[2]' -strip editors/vscode/icons/veroxin-vexcfg.png
magick 'assets/icons/veroxin_elephant_mascot.ico[5]' -strip editors/vscode/icon.png
```
