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

Install the file-manager integration for the current user with:

```sh
./install-file-icons.sh
```

and remove it with `./install-file-icons.sh --uninstall`. On Windows, run
`install-file-icons.bat` to register the same two icons per user; `/uninstall` removes the
associations.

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
