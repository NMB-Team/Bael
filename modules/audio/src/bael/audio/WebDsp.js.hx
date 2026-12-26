package bael.audio;

import js.html.audio.*;

/** Browser DSP primitives used by the source effect chain.
 * All delay lines and feedback loops are owned by WebAudio. No Haxe code runs
 * in the audio rendering thread. */
class WebDsp {
	public static inline function clamp(value:Float, lo:Float, hi:Float, fallback:Float):Float
		return Math.isFinite(value) ? Math.max(lo, Math.min(hi, value)) : fallback;

	public static inline function frequency(ctx:BaseAudioContext, value:Float, fallback:Float):Float
		return clamp(value, Math.min(20., ctx.sampleRate * .499), ctx.sampleRate * .499, Math.min(fallback, ctx.sampleRate * .499));

	public static inline function q(value:Float):Float
		return clamp(value, .1, 18., .707);

	public static inline function wet(value:Float):Float
		return clamp(value, 0., 1., 0.);

	/** AudioParam values are float32. Skip equal writes when an effect's
	 * public properties are reapplied every frame. */
	public static inline function param(target:AudioParam, value:Float) {
		final stored:Float = js.Syntax.code("Math.fround({0})", value);

		if (target.value != stored)
			target.value = stored;
	}

	/** Delay history must not be discarded when a queued input ends and
	 * WebAudio changes the graph's inferred channel count. */
	public static inline function fixedChannels(node:AudioNode, channels:Int) {
		node.channelCount = channels;
		node.channelCountMode = EXPLICIT;
		node.channelInterpretation = SPEAKERS;
	}

	/** WebAudio uses decibels for the Q parameter of low/high-pass filters,
	 * whereas the public DSP API uses a linear Q value. */
	public static inline function highPass(node:BiquadFilterNode, cutoffHz:Float, resonance:Float) {
		param(node.frequency, frequency(node.context, cutoffHz, 80.));
		param(node.Q, 20. * Math.log(q(resonance)) / Math.log(10.));
	}
}

/** Low/high shelves and a parametric peaking band in series. */
class WebEqualizer {
	public final low:BiquadFilterNode;
	public final mid:BiquadFilterNode;
	public final high:BiquadFilterNode;

	public function new(ctx:BaseAudioContext) {
		low = ctx.createBiquadFilter();
		low.type = LOWSHELF;
		mid = ctx.createBiquadFilter();
		mid.type = PEAKING;
		high = ctx.createBiquadFilter();
		high.type = HIGHSHELF;
		low.connect(mid);
		mid.connect(high);
	}

	public function set(lowGainDb:Float, midGainDb:Float, highGainDb:Float, lowHz:Float, midHz:Float, highHz:Float, midQ:Float) {
		WebDsp.param(low.frequency, WebDsp.frequency(low.context, lowHz, 200.));
		WebDsp.param(mid.frequency, WebDsp.frequency(mid.context, midHz, 1000.));
		WebDsp.param(high.frequency, WebDsp.frequency(high.context, highHz, 6000.));
		WebDsp.param(low.gain, WebDsp.clamp(lowGainDb, -24., 24., 0.));
		WebDsp.param(mid.gain, WebDsp.clamp(midGainDb, -24., 24., 0.));
		WebDsp.param(high.gain, WebDsp.clamp(highGainDb, -24., 24., 0.));
		WebDsp.param(mid.Q, WebDsp.q(midQ));
	}

	public function dispose() {
		low.disconnect();
		mid.disconnect();
		high.disconnect();
	}

	public function fresh():WebEqualizer {
		final next = new WebEqualizer(low.context);
		next.set(low.gain.value, mid.gain.value, high.gain.value, low.frequency.value, mid.frequency.value, high.frequency.value, mid.Q.value);
		dispose();

		return next;
	}
}

/** Wet/dry delay with bounded feedback; graph topology only changes on
 * creation, disposal, or a zero/nonzero feedback transition. */
class WebDelay {
	final ctx:BaseAudioContext;

	public final input:GainNode;
	public final output:GainNode;

	final dry:GainNode;
	final delayed:DelayNode;
	final feedbackNode:GainNode;
	final wetNode:GainNode;
	var feedbackConnected = false;
	var configured = false;
	var seconds = .2;
	var feedback = 0.;
	var mix = 0.;

	public function new(ctx:BaseAudioContext) {
		this.ctx = ctx;
		input = ctx.createGain();
		output = ctx.createGain();
		dry = ctx.createGain();
		delayed = ctx.createDelay(2.);
		WebDsp.fixedChannels(delayed, 2);
		feedbackNode = ctx.createGain();
		wetNode = ctx.createGain();
		input.connect(dry);
		dry.connect(output);
		input.connect(delayed);
		delayed.connect(wetNode);
		wetNode.connect(output);
		set(seconds, feedback, mix);
	}

	public function set(seconds:Float, feedback:Float, wet:Float) {
		seconds = WebDsp.clamp(seconds, .001, 2., .2);
		feedback = WebDsp.clamp(feedback, 0., .95, 0.);
		wet = WebDsp.wet(wet);

		if (configured && this.seconds == seconds && this.feedback == feedback && mix == wet)
			return;

		configured = true;
		this.seconds = seconds;
		this.feedback = feedback;
		mix = wet;
		delayed.delayTime.value = this.seconds;
		feedbackNode.gain.value = this.feedback;
		dry.gain.value = 1. - mix;
		wetNode.gain.value = mix;

		// break the feedback loop so delays can be shorter than one render quantum
		if (!feedbackConnected && this.feedback > 0.) {
			delayed.connect(feedbackNode);
			feedbackNode.connect(delayed);
			feedbackConnected = true;
		} else if (feedbackConnected && this.feedback <= 0.) {
			delayed.disconnect(feedbackNode);
			feedbackNode.disconnect();
			feedbackConnected = false;
		}
	}

	public function dispose() {
		input.disconnect();
		dry.disconnect();
		delayed.disconnect();
		feedbackNode.disconnect();
		wetNode.disconnect();
		output.disconnect();
	}

	public function fresh():WebDelay {
		final next = new WebDelay(ctx);
		next.set(seconds, feedback, mix);
		dispose();

		return next;
	}
}

private class ReverbComb {
	public final send:GainNode;
	public final delay:DelayNode;
	public final damping:BiquadFilterNode;
	public final feedback:GainNode;
	public final level:GainNode;
	public final baseDelay:Float;

	public function new(ctx:BaseAudioContext, baseDelay:Float) {
		this.baseDelay = baseDelay;
		send = ctx.createGain();
		delay = ctx.createDelay(.12);
		WebDsp.fixedChannels(delay, 1);
		damping = ctx.createBiquadFilter();
		WebDsp.fixedChannels(damping, 1);
		damping.type = LOWPASS;
		damping.Q.value = -3.;
		feedback = ctx.createGain();
		level = ctx.createGain();
		level.gain.value = .25;
		send.connect(delay);
		delay.connect(damping);
		damping.connect(feedback);
		feedback.connect(delay);
		delay.connect(level);
	}

	public function set(decay:Float, damp:Float, room:Float) {
		final duration = baseDelay * (.6 + room);
		delay.delayTime.value = duration;

		// each pass attenuates the signal by its share of the 60 dB decay
		final g = Math.min(.999, Math.pow(10., -3. * duration / decay));
		feedback.gain.value = g;

		// normalize the input like the native comb to bound sustained gain
		send.gain.value = 1. - g;

		final nyquist = damping.context.sampleRate * .499;
		final low = Math.min(500., nyquist);
		damping.frequency.value = nyquist * Math.pow(low / nyquist, damp);
	}

	public function dispose() {
		send.disconnect();
		delay.disconnect();
		damping.disconnect();
		feedback.disconnect();
		level.disconnect();
	}
}

/** Stereo algorithmic reverb: pre-delay, four damped feedback combs per
 * channel, differing left/right delays, with an independent wet/dry mix.
 * Parameters update existing AudioParams without allocating impulses or
 * rebuilding the graph. The delay buffers are reset by replacing the graph
 * when playback stops or the effect is disabled. */
class WebReverb {
	final ctx:BaseAudioContext;

	public final input:GainNode;
	public final output:GainNode;

	final dry:GainNode;
	final wetNode:GainNode;
	final preDelay:DelayNode;
	final splitter:ChannelSplitterNode;
	final merger:ChannelMergerNode;
	final combs:Array<ReverbComb> = [];
	var configured = false;
	var mix = 0.;
	var decay = 1.5;
	var damping = .5;
	var preDelaySeconds = .02;
	var roomSize = .5;

	public function new(ctx:BaseAudioContext) {
		this.ctx = ctx;
		input = ctx.createGain();

		// let the browser mix to stereo before splitting channels
		input.channelCount = 2;
		input.channelCountMode = EXPLICIT;
		input.channelInterpretation = SPEAKERS;
		output = ctx.createGain();
		dry = ctx.createGain();
		wetNode = ctx.createGain();
		preDelay = ctx.createDelay(.3);
		WebDsp.fixedChannels(preDelay, 2);
		splitter = ctx.createChannelSplitter(2);
		merger = ctx.createChannelMerger(2);
		input.connect(dry);
		dry.connect(output);
		input.connect(preDelay);
		preDelay.connect(splitter);

		for (ch in 0...2) {
			final times = [.0297, .0371, .0411, .0437];

			for (t in times) {
				final comb = new ReverbComb(ctx, t + ch * .0017);
				splitter.connect(comb.send, ch);
				comb.level.connect(merger, 0, ch);
				combs.push(comb);
			}
		}

		merger.connect(wetNode);
		wetNode.connect(output);
		set(mix, decay, damping, preDelaySeconds, roomSize);
	}

	public function set(wet:Float, decaySeconds:Float, damping:Float, preDelaySeconds:Float, roomSize:Float) {
		wet = WebDsp.wet(wet);
		decaySeconds = WebDsp.clamp(decaySeconds, .1, 20., 1.5);
		damping = WebDsp.clamp(damping, 0., 1., .5);
		preDelaySeconds = WebDsp.clamp(preDelaySeconds, 0., .3, .02);
		roomSize = WebDsp.clamp(roomSize, 0., 1., .5);

		if (configured
			&& mix == wet
			&& decay == decaySeconds
			&& this.damping == damping
			&& this.preDelaySeconds == preDelaySeconds
			&& this.roomSize == roomSize)
			return;
		configured = true;
		mix = wet;
		decay = decaySeconds;
		this.damping = damping;
		this.preDelaySeconds = preDelaySeconds;
		this.roomSize = roomSize;
		dry.gain.value = 1. - mix;
		wetNode.gain.value = mix;
		preDelay.delayTime.value = this.preDelaySeconds;

		for (comb in combs)
			comb.set(decay, this.damping, this.roomSize);
	}

	public function dispose() {
		input.disconnect();
		dry.disconnect();
		preDelay.disconnect();
		splitter.disconnect();

		for (comb in combs)
			comb.dispose();
		merger.disconnect();
		wetNode.disconnect();
		output.disconnect();
	}

	public function fresh():WebReverb {
		final next = new WebReverb(ctx);
		next.set(mix, decay, damping, preDelaySeconds, roomSize);
		dispose();

		return next;
	}
}
