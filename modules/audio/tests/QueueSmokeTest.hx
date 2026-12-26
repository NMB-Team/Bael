import bael.audio.QueueDriver;
import bael.audio.SampleFormat;
import bael.audio.Miniaudio;

import haxe.io.Bytes;

/** Native module ABI and lifetime smoke; silence only, no graphics/window required. */
class QueueSmokeTest {
	static function ensure(ok:Bool, message:String) {
		if (!ok)
			throw message;
	}

	static function main() {
		ensure(Miniaudio.init(), Miniaudio.describeLastError());

		final driver = new QueueDriver();
		ensure(driver.getSampleRate() > 0, "Invalid device sample rate");

		final source = driver.createSource();
		final pcm = Bytes.alloc(480 * 2 * 4);
		final a = driver.createBuffer();
		final b = driver.createBuffer();
		driver.setBufferData(a, pcm, pcm.length, F32, 2, 48000);
		driver.setBufferData(b, pcm, pcm.length, F32, 2, 48000);
		driver.queueBuffer(source, a, 0, false);
		driver.queueBuffer(source, b, 0, true);

		var rejected = false;
		try driver.destroyBuffer(a) catch (_:Dynamic)
			rejected = true;
		ensure(rejected, "Destroying a queued buffer must fail");

		// the queue holds its own engine lease
		Miniaudio.uninit();
		driver.setSourceVolume(source, 0.);
		driver.playSource(source);

		final deadline = Sys.time() + 3.;

		while (driver.getProcessedBuffers(source) < 2 && Sys.time() < deadline) {
			Sys.sleep(.003);
			hl.Gc.major();
		}

		ensure(driver.getProcessedBuffers(source) == 2, "Native queue did not finish in time");
		ensure(driver.getPlayedSampleCount(source) == 960, "Incorrect source sample count");
		driver.unqueueBuffer(source, a);
		driver.unqueueBuffer(source, b);
		driver.stopSource(source);
		driver.destroySource(source);
		driver.destroyBuffer(a);
		driver.destroyBuffer(b);
		driver.dispose();
		Sys.println("Bael audio queue module and engine lease smoke passed.");
	}
}
