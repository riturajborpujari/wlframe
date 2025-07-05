# wlframe
A basic wallpaper app made with [GTK4 layer
shell](https://github.com/wmww/gtk4-layer-shell)

## Building

The following packages are required
- Essential build tools (`gcc`, `make`, `libc`)
- `pkg-config`
- `gtk4`
  [https://gitlab.gnome.org/GNOME/gtk](https://gitlab.gnome.org/GNOME/gtk)
- `gtk4-layer-shell`
  [https://github.com/wmww/gtk4-layer-shell](https://github.com/wmww/gtk4-layer-shell)

Note: you might need their `dev` versions to build this

Run `make` to build the application `wlframe`.

You can run it directly with `./wlframe` or move it to some install directory
like

`install -m755 ./wlframe /usr/local/bin`

After which, `wlframe` should be available in your path
