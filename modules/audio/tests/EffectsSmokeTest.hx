import bael.audio.QueueDriver;
import bael.audio.SampleFormat;

import haxe.io.Bytes;

/** Native module ABI and concurrent GC smoke without windows or audible PCM.
	Pass "hrtf" or "fallback" to assert the packaged capability explicitly. */
class EffectsSmokeTest {
	static function check(ok:Bool, message:String) {
		if (!ok)
			throw message;
	}

	static function main() {
		final driver = new QueueDriver();
		final available = driver.hasHrtf();
		final arg = Sys.args()[0];

		if (arg == "hrtf")
			check(available, "Expected packaged HRTF");

		if (arg == "fallback")
			check(!available, "Missing/disabled HRTF must be unavailable");

		final source = driver.createSource();
		check(driver.setSourceHrtf(source, true) == available, "Unexpected HRTF source capability");
		driver.setSourceSpatialization(source, true, 1., 0., 0., 0., 0., -1., 0., 1., 100.);
		driver.setSourceHighPass(source, true, 80., .7);
		driver.setSourceEqualizer(source, true, 2., -3., 1., 250., 1200., 7000., .8);
		driver.setSourceDelay(source, true, .02, .25, .25);
		driver.setSourceReverb(source, true, .3, .2, .4, .01, .5);
		driver.setSourceVolume(source, 0.); // test only silence
		final b = driver.createBuffer();
		final pcm = Bytes.alloc(480 * 2 * 4);
		driver.setBufferData(b, pcm, pcm.length, F32, 2, 48000);
		driver.queueBuffer(source, b, 0, true);
		driver.playSource(source);

		final deadline = Sys.time() + 3.;
		var updates = 0;

		while (driver.getProcessedBuffers(source) == 0 && Sys.time() < deadline) {
			driver.setSourceDelay(source, true, .02, .25, .25 + .01 * (updates % 10));
			driver.setSourceEqualizer(source, true, 2., -3., 1., 250., 1200. + updates, 7000., .8);
			++updates;
			Sys.sleep(.003);
			hl.Gc.major();
		}

		check(driver.getProcessedBuffers(source) == 1, "Native effect queue did not retire PCM");
		check(driver.getPlayedSampleCount(source) == 480, "Effect processing changed PCM sample position");
		driver.unqueueBuffer(source, b);
		driver.stopSource(source);
		driver.setSourceHrtf(source, false);
		driver.destroySource(source);
		driver.destroyBuffer(b);
		driver.dispose();
		Sys.println("Bael effects ABI, queue and HRTF capability passed: " + available);
	}
}
