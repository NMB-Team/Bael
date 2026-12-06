package;

import bael.Platform;
import bael.Window;
import bael.display.Display;
import bael.Event;
import bael.EventType;
import bael.window.WindowStateChange;

class ExampleWindow {
	static function main() {
		// bael can be used without graphics API and working just with one hdll. that's cool
		Platform.init(None);

		Sys.println("BAEL Window example");
		Sys.println('Keyboard layout: ${Platform.detectKeyboardLayout()}');

		// show detected displays
		for (display in Display.all()) {
			Sys.println('Display "${display.name}": ${display.width}x${display.height} at ${display.x},${display.y}');
		}

		// create a regular resizable window
		final window = Window.create({
			title: "BAEL Example",
			width: 800,
			height: 500,
			resizable: true
		});

		window.setMinSize(320, 240);

		final aspectApplied = switch (Sys.args()[0]) {
			case "current": window.lockAspectRatio();
			case "fixed": window.lockAspectRatio(16 / 9);
			case "range": window.setAspectRatio(4 / 3, 16 / 9);
			default: true;
		};
		if (!aspectApplied)
			Sys.println("Could not set the window aspect ratio");

		// supported platforms may use a native dark title bar, but sdl adapt it by system prefer
		window.setDarkMode(true);

		if (Platform.isLinux())
			trace("App working on linux, yay");
		else if (Platform.isWindows())
			trace("App workin on windows , woohoo");

		trace(Platform.videoBackend);

		switch (Platform.videoBackend) {
			case Wayland:
				trace("Wayland session");

			case X11:
				trace("X11 session");

			default:
		}

		final event = new Event();
		var running = true;

		while (running) {
			while (Platform.pollEvent(event)) {
				switch (event.type) {
					case EventType.Quit:
						running = false;

					case EventType.WindowState:
						switch (event.state) {
							case WindowStateChange.Close:
								running = false;

							case WindowStateChange.Resize:
								Sys.println('Window resized: ${window.width}x${window.height}');

							default:
						}

					case EventType.MouseMove:
						// make mouse input immediately visible without needing a renderer
						window.title = 'BAEL Example | mouse ${event.mouseX}, ${event.mouseY}';

					case EventType.MouseDown:
						Sys.println('Mouse button ${event.button} at ${event.mouseX}, ${event.mouseY}');

					case EventType.MouseWheel:
						Sys.println('Mouse wheel: ${event.wheelDelta}');

					case EventType.KeyDown:
						Sys.println('Key down: keyCode=${event.keyCode}, scanCode=${event.scanCode}');

					case EventType.KeyUp:
						Sys.println('Key up: keyCode=${event.keyCode}');

					default:
				}
			}

			// don't busy-loop at 100% CPU
			Platform.delay(8);
		}

		window.destroy();
		Platform.quit();

		Sys.println("Bye bye!");
	}
}
