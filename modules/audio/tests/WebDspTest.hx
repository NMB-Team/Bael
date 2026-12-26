import bael.audio.WebDsp.WebDelay;
import bael.audio.WebDsp.WebEqualizer;
import bael.audio.WebDsp.WebReverb;
import bael.audio.WebDsp;

import js.html.audio.*;
import js.lib.Promise;

/** Deterministic generated PCM fixture. No physical device or music files. */
class WebDspTest {
	static inline final RATE = 48000;

	static function check(condition:Bool, message:String) {
		if (!condition)
			throw message;
	}

	static function end(message:String) {
		js.Browser.document.body.textContent = message;
	}

	static function context(seconds:Float):OfflineAudioContext {
		return new OfflineAudioContext(2, Std.int(RATE * seconds), RATE);
	}

	static function impulse(ctx:BaseAudioContext, target:AudioNode) {
		final src = ctx.createBufferSource();
		src.buffer = ctx.createBuffer(1, 1, RATE);
		src.buffer.getChannelData(0)[0] = 1.;
		src.connect(target);
		src.start(0.);
	}

	static function peak(b:AudioBuffer, ch:Int, from:Float, to:Float):Float {
		final a = b.getChannelData(ch);
		var abs = 0.;

		for (i in Std.int(from * RATE)...Std.int(to * RATE))
			abs = Math.max(abs, Math.abs(a[i]));

		return abs;
	}

	static function energy(b:AudioBuffer, ch:Int, from:Float, to:Float):Float {
		final a = b.getChannelData(ch);
		var sum = 0.;

		for (i in Std.int(from * RATE)...Std.int(to * RATE))
			sum += a[i] * a[i];

		return sum;
	}

	static function delayTest():Promise<Dynamic> {
		final ctx = context(.7);
		final d = new WebDelay(ctx);
		d.set(.1, .5, 1.);
		d.output.connect(ctx.destination);
		impulse(ctx, d.input);

		return ctx.startRendering().then(function(b) {
			check(peak(b, 0, 0., .095) < 1e-6, "delay must not mix a dry impulse when wet=1");
			check(Math.abs(peak(b, 0, .098, .103) - 1.) < 1e-3, "first echo at 100ms: " + peak(b, 0, .098, .103));
			check(Math.abs(peak(b, 0, .198, .205) - .5) < 1e-3, "feedback echo at 200ms: " + peak(b, 0, .198, .205));
			check(Math.abs(peak(b, 0, .298, .307) - .25) < 1e-3, "feedback decay");

			return null;
		});
	}

	static function reverbTest():Promise<Dynamic> {
		final ctx = context(1.7);
		final r = new WebReverb(ctx);
		r.set(1., .6, .35, .02, .5);
		r.output.connect(ctx.destination);
		impulse(ctx, r.input);

		return ctx.startRendering().then(function(b) {
			check(peak(b, 0, 0., .045) < 1e-6, "reverb pre-delay and first comb");

			final early = energy(b, 0, .045, .25);
			final late = energy(b, 0, .5, 1.);
			final right = energy(b, 1, .045, .25);
			check(early > .001 && right > .001, "wet stereo reverb: " + early + ", " + right + ", " + late);
			check(late > 0. && late < early * .01, "reverb decays");

			final l = b.getChannelData(0);
			final r = b.getChannelData(1);
			var difference = 0.;

			for (i in 0...b.length)
				difference += Math.abs(l[i] - r[i]);
			check(difference > .1, "stereo combs are decorrelated");

			return null;
		});
	}

	static function sine(ctx:BaseAudioContext, target:AudioNode, hz:Float) {
		final src = ctx.createOscillator();
		src.type = SINE;
		src.frequency.value = hz;
		src.connect(target);
		src.start(0.);
	}

	static function equalizerTest():Promise<Dynamic> {
		final ctx = context(.2);
		final eq = new WebEqualizer(ctx);
		eq.set(0., -12., 0., 200., 1000., 6000., 1.);
		eq.high.connect(ctx.destination);
		sine(ctx, eq.low, 1000.);

		return ctx.startRendering().then(function(b) {
			final rms = Math.sqrt(energy(b, 0, .1, .2) / (RATE * .1));
			check(rms > .15 && rms < .20, "12dB peak-cut amplitude: " + rms);

			return null;
		});
	}

	static function highPassTest():Promise<Dynamic> {
		final ctx = context(.2);
		final hp = ctx.createBiquadFilter();
		hp.type = HIGHPASS;
		WebDsp.highPass(hp, 1000., .707);
		hp.connect(ctx.destination);
		sine(ctx, hp, 100.);

		return ctx.startRendering().then(function(b) {
			final rms = Math.sqrt(energy(b, 0, .1, .2) / (RATE * .1));
			check(rms < .012 && rms > .004, "high-pass attenuation: " + rms);

			return null;
		});
	}

	static function hrtfTest():Promise<Dynamic> {
		final ctx = context(.15);
		final p = ctx.createPanner();
		p.panningModel = HRTF;
		p.rolloffFactor = 0.;
		p.setPosition(1., 0., -1.);
		p.connect(ctx.destination);
		impulse(ctx, p);

		return ctx.startRendering().then(function(b) {
			final l = energy(b, 0, 0., .1);
			final r = energy(b, 1, 0., .1);
			check(l > 0.0001 && r > 0.0001 && r > l * 1.1, "binaural right spatialization: " + l + ", " + r);

			// a single spike would also pass through a simple delay
			var count = 0;
			final samples = b.getChannelData(0);

			for (i in 0...samples.length)
				if (Math.abs(samples[i]) > 1e-4)
					++count;
			check(count > 8, "HRTF must not be ordinary instantaneous panning");

			return null;
		});
	}

	static function clearDelayTest():Promise<Dynamic> {
		final ctx = context(.5);
		var d = new WebDelay(ctx);
		d.set(.1, .8, 1.);
		d.output.connect(ctx.destination);
		impulse(ctx, d.input);

		// older Haxe externs omit OfflineAudioContext.suspend
		final suspended:Promise<Dynamic> = js.Syntax.code("{0}.suspend(0.15)", ctx);
		suspended.then(function(_) {
			d = d.fresh();
			d.output.connect(ctx.destination);
			js.Syntax.code("{0}.resume()", ctx);

			return null;
		});

		return ctx.startRendering().then(function(b) {
			check(peak(b, 0, .098, .103) > .9, "first delay before reset");
			check(peak(b, 0, .19, .45) < 1e-6, "delay feedback tail reset on fresh graph");

			return null;
		});
	}

	static function main() {
		try {
			delayTest().then(_ -> reverbTest())
				.then(_ -> equalizerTest())
				.then(_ -> highPassTest())
				.then(_ -> hrtfTest())
				.then(_ -> clearDelayTest())
				.then(function(_) {
					end("PASS: delay/feedback, stereo reverb/decay, EQ, high-pass, HRTF impulse, cleared tails");

					return null;
				})
				.catchError(function(e) {
					end("FAIL: " + e);

					return null;
				});
		} catch (e:Dynamic)
			end("FAIL: " + e);
	}
}
