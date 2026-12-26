package bael.audio;

#if js
import js.html.audio.AudioContext;
import js.html.audio.AudioBuffer;
import js.html.audio.GainNode;
import js.html.audio.AudioNode;

/** Browser audio device, independent of Bael's window and graphics modules. */
class WebContext {
	static var context:AudioContext;
	static var waiting = false;
	static var buffers:Array<AudioBuffer> = [];
	static var gains:Array<GainNode> = [];
	public static var masterGain(default, null):GainNode;

	public static function get():AudioContext {
		if (context != null)
			return context;

		try {
			context = new AudioContext();
		} catch (_:Dynamic) {
			context = js.Syntax.code("new window.webkitAudioContext()");
		}

		masterGain = context.createGain();
		masterGain.connect(context.destination);
		context.addEventListener("statechange", function(_) {
			if (context.state == SUSPENDED)
				waitForInput();
		});

		if (context.state == SUSPENDED)
			waitForInput();

		return context;
	}

	static function waitForInput() {
		if (waiting)
			return;

		waiting = true;

		final doc = js.Browser.document;
		doc.addEventListener("click", resume);
		doc.addEventListener("keydown", resume);
		doc.addEventListener("touchend", resume);
	}

	static function resume(_:js.html.Event) {
		context.resume().then(function(_) {
			if (context.state == RUNNING && waiting) {
				final doc = js.Browser.document;
				doc.removeEventListener("click", resume);
				doc.removeEventListener("keydown", resume);
				doc.removeEventListener("touchend", resume);
				waiting = false;
			}

			return null;
		}, function(_) return null);
	}

	public static function takeGain():GainNode {
		return gains.length > 0 ? gains.pop() : get().createGain();
	}

	public static function releaseGain(gain:GainNode) {
		gain.disconnect();
		gain.gain.value = 1;

		if (gains.length < 64)
			gains.push(gain);
	}

	public static function takeBuffer(channels:Int, frames:Int, rate:Int):AudioBuffer {
		for (i in 0...buffers.length) {
			final b = buffers[i];

			if (b.numberOfChannels == channels && b.length == frames && b.sampleRate == rate) {
				buffers.splice(i, 1);

				return b;
			}
		}

		return get().createBuffer(channels, frames, rate);
	}

	public static function releaseBuffer(b:AudioBuffer) {
		// keep full songs out of the global pool
		if (b != null && b.length <= 48000 * 2 && buffers.length < 32)
			buffers.push(b);
	}

	/** decodeAudioData may detach its input. Pass a copy, not resource-cache bytes. */
	public static function decode(bytes:haxe.io.Bytes, success:AudioBuffer -> Void, ?failure:Dynamic -> Void) {
		get().decodeAudioData(bytes.sub(0, bytes.length).getData(), success, failure);
	}
}
#end
