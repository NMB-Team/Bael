# Window Example

A minimal BAEL platform example showing how to create a native window and process common window, keyboard and mouse events.

## Build

Run the commands from this directory:

```sh
haxe build-window.hxml
```

This produces:

```text
exwindow.hl
```

## Run

```sh
minta exwindow.hl
```

The window example does not use a graphics backend. MintaVM only needs to find `bael.hdll`.

Pass `current` to lock the starting client ratio, `fixed` to lock to 16:9,
or `range` to allow ratios from 4:3 to 16:9. For example, run
`minta exwindow.hl range` and drag a window edge or corner.

## Relevant API

The example is intentionally small and mainly uses:

```haxe
Platform.init();
Window.create(...);
Platform.pollEvent(event);
window.destroy();
Platform.quit();
```

Use this example as the starting point when you only need BAEL's platform, window and input functionality.
