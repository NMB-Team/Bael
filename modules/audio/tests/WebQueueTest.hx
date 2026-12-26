import bael.audio.QueueDriver;
import bael.audio.SampleFormat;

import haxe.io.Bytes;
import haxe.Timer;

class WebQueueTest {
	static function check(condition:Bool, message:String) {
		if (!condition)
			throw message;
	}

	static function complete(message:String) {
		js.Browser.document.body.textContent = message;
	}

	static function waitUntil(condition:Void -> Bool, next:Void -> Void, deadline:Float) {
		try {
			if (condition())
				next();
			else if (Timer.stamp() > deadline)
				throw "Timed out waiting for audio";
			else
				Timer.delay(() -> waitUntil(condition, next, deadline), 10);
		} catch (e:Dynamic)
			complete("FAIL: " + e);
	}

	static function main() {
		try {
			var q = new QueueDriver();
			q.ctx.resume().then(function(_) {
				try run(q) catch (e:Dynamic)
					complete("FAIL: " + e);

				return null;
			}, function(e) {
				complete("FAIL: " + e);

				return null;
			});
		} catch (e:Dynamic)
			complete("FAIL: " + e);
	}

	static function run(q:QueueDriver) {
		final rate = q.getSampleRate();
		final frames = Std.int(rate / 10);
		final b = q.createBuffer();
		final c = q.createBuffer();
		final pcm = Bytes.alloc(frames * 4);

		for (i in 0...frames) {
			pcm.setUInt16(i * 4, 16384);
			pcm.setUInt16(i * 4 + 2, 49152);
		}

		q.setBufferData(b, pcm, pcm.length, I16, 2, rate);
		check(b.inst.getChannelData(0)[0] == .5, "PCM left");
		check(b.inst.getChannelData(1)[0] == -.5, "PCM right");
		q.setBufferData(c, pcm, pcm.length, I16, 2, rate);

		final s = q.createSource();
		q.setMasterVolume(.03);
		q.setSourceVolume(s, .5);
		q.setSourcePitch(s, 1.);
		q.setSourceLowPass(s, true, .5);
		q.setSourceHighPass(s, true, 80., .707);
		q.setSourceEqualizer(s, true, 1., -3., 1., 200., 1000., 6000., 1.);
		q.setSourceDelay(s, true, .03, .4, .2);
		q.setSourceReverb(s, true, .15, .5, .4, .02, .5);
		check(q.hasHrtf() && q.setSourceHrtf(s, true), "HRTF advertised/enabled before spatialization");

		final delay = s.delay;
		final reverb = s.reverb;
		final eq = s.equalizer;
		final hp = s.highPass;

		// parameter updates must reuse the graph
		q.setSourceHighPass(s, true, 85., .707);
		q.setSourceEqualizer(s, true, 1., -2., 1., 200., 1000., 6000., 1.);
		q.setSourceDelay(s, true, .05, .4, .2);
		q.setSourceReverb(s, true, .2, .5, .4, .02, .5);
		check(s.delay == delay && s.reverb == reverb && s.equalizer == eq && s.highPass == hp, "effect updates reuse nodes");
		q.setSourceSpatialization(s, true, 0., 0., -1., 0., 0., -1., 1., 1., 10.);
		check(s.panner.panningModel == HRTF, "HRTF panner selected");
		q.queueBuffer(s, b, Std.int(frames / 2), false);
		q.queueBuffer(s, c, 0, true);
		check(q.getProcessedBuffers(s) == 0, "queued before play");

		var rejected = false;
		try q.destroyBuffer(b) catch (_:Dynamic)
			rejected = true;
		check(rejected, "queued buffer lifetime");
		q.playSource(s);
		waitUntil(() -> q.getProcessedBuffers(s) == 2, function() {
			check(q.getPlayedSampleCount(s) == frames + frames - Std.int(frames / 2), "seek offset/count");
			q.unqueueBuffer(s, b);
			check(q.getPlayedSampleCount(s) == frames + frames - Std.int(frames / 2), "completed chunk offset");
			q.unqueueBuffer(s, c);
			check(q.getPlayedSampleCount(s) == 0, "end reset");
			check(s.delay == delay && s.reverb == reverb, "tails persist after drained queue");
			check(q.setSourceHrtf(s, false) && s.panner.panningModel == EQUALPOWER, "ordinary panner restored");
			q.setSourceSpatialization(s, false, 0., 0., 0., 0., 0., -1., 1., 1., 10.);
			q.setSourceLowPass(s, false, 1.);

			// refilling a drained source should resume playback automatically
			q.queueBuffer(s, b, 0, true);
			q.setSourcePitch(s, 2.);
			waitUntil(() -> q.getProcessedBuffers(s) == 1, function() {
				check(q.getPlayedSampleCount(s) == frames, "pitch frame count");
				q.stopSource(s);
				check(s.delay != delay && s.reverb != reverb, "stop resets delay and reverb histories");
				q.setSourceHighPass(s, false, 80., .707);
				q.setSourceEqualizer(s, false, 0., 0., 0., 200., 1000., 6000., 1.);
				q.setSourceDelay(s, false, .03, .4, .2);
				q.setSourceReverb(s, false, .15, .5, .4, .02, .5);
				check(s.destination == s.gain, "all effects bypassed without extra graph nodes");
				q.unqueueBuffer(s, b);
				check(q.getPlayedSampleCount(s) == 0, "stop resets");
				q.destroySource(s);
				q.destroyBuffer(c);
				q.destroyBuffer(b);
				q.dispose();
				complete("PASS: queue, PCM, seek, DSP graph reuse/bypass, HRTF, pitch, underrun, tail reset, disposal");
			}, Timer.stamp() + 5.);
		}, Timer.stamp() + 5.);
	}
}
