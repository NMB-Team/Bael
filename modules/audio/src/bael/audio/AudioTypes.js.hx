package bael.audio;

import js.html.audio.*;

import bael.audio.WebDsp.WebDelay;
import bael.audio.WebDsp.WebReverb;
import bael.audio.WebDsp.WebEqualizer;

/** A reusable interleaved-PCM buffer, deinterleaved by WebAudio. */
class BufferHandle {
	public var inst:AudioBuffer;
	public var samples:Int = 0;
	public var ready:Bool = false;
	public var refs:Int = 0;
	public var disposed:Bool = false;

	public function new() {}
}

class SourceHandle {
	public final master:GainNode;
	public var gain:GainNode;
	public var lowPass:BiquadFilterNode;
	public var highPass:BiquadFilterNode;
	public var equalizer:WebEqualizer;
	public var delay:WebDelay;
	public var reverb:WebReverb;
	public var hrtf:Bool = false;
	public var panner:PannerNode;
	public var destination:AudioNode;
	public var buffers:Array<QueuedBuffer> = [];
	public var pitch:Float = 1.;
	public var sampleOffset:Int = 0;
	public var playing:Bool = false;
	public var disposed:Bool = false;

	public function new(master:GainNode) {
		this.master = master;
		gain = WebContext.takeGain();
		reconnect();
	}

	public function reconnect() {
		if (lowPass != null)
			lowPass.disconnect();

		if (panner != null)
			panner.disconnect();

		if (highPass != null)
			highPass.disconnect();

		if (equalizer != null)
			equalizer.high.disconnect();

		if (delay != null)
			delay.output.disconnect();

		if (reverb != null)
			reverb.output.disconnect();

		gain.disconnect();
		gain.connect(master);
		destination = gain;

		if (reverb != null) {
			reverb.output.connect(destination);
			destination = reverb.input;
		}

		if (delay != null) {
			delay.output.connect(destination);
			destination = delay.input;
		}

		if (equalizer != null) {
			equalizer.high.connect(destination);
			destination = equalizer.low;
		}

		if (highPass != null) {
			highPass.connect(destination);
			destination = highPass;
		}

		if (lowPass != null) {
			lowPass.connect(destination);
			destination = lowPass;
		}

		if (panner != null) {
			panner.connect(destination);
			destination = panner;
		}

		for (entry in buffers) {
			if (entry.node != null) {
				entry.node.disconnect();
				entry.node.connect(destination);
			}
		}
	}

	/** Called by stop after the scheduled sources have been disconnected.
	 * WebAudio provides no reset for delay/filter histories. Replace only
	 * enabled nodes, retaining their current settings for source reuse. */
	public function clearEffectHistory() {
		if (lowPass == null && highPass == null && equalizer == null && delay == null && reverb == null && (panner == null || !hrtf))
			return;

		if (lowPass != null)
			lowPass = freshFilter(lowPass);

		if (highPass != null)
			highPass = freshFilter(highPass);

		if (equalizer != null)
			equalizer = equalizer.fresh();

		if (delay != null)
			delay = delay.fresh();

		if (reverb != null)
			reverb = reverb.fresh();

		if (panner != null && hrtf) {
			// binaural convolution can leave a short tail
			final old = panner;
			panner = old.context.createPanner();
			panner.panningModel = HRTF;
			panner.distanceModel = old.distanceModel;
			panner.setPosition(old.positionX.value, old.positionY.value, old.positionZ.value);
			panner.setOrientation(old.orientationX.value, old.orientationY.value, old.orientationZ.value);
			panner.refDistance = old.refDistance;
			panner.maxDistance = old.maxDistance;
			panner.rolloffFactor = old.rolloffFactor;
			panner.coneInnerAngle = old.coneInnerAngle;
			panner.coneOuterAngle = old.coneOuterAngle;
			panner.coneOuterGain = old.coneOuterGain;
			old.disconnect();
		}

		reconnect();
	}

	static function freshFilter(old:BiquadFilterNode):BiquadFilterNode {
		final node = old.context.createBiquadFilter();
		node.type = old.type;
		node.frequency.value = old.frequency.value;
		node.Q.value = old.Q.value;
		node.gain.value = old.gain.value;
		node.detune.value = old.detune.value;
		old.disconnect();

		return node;
	}

	public function disposeEffects() {
		if (panner != null)
			panner.disconnect();

		if (lowPass != null)
			lowPass.disconnect();

		if (highPass != null)
			highPass.disconnect();

		if (equalizer != null)
			equalizer.dispose();

		if (delay != null)
			delay.dispose();

		if (reverb != null)
			reverb.dispose();

		panner = null;
		lowPass = null;
		highPass = null;
		equalizer = null;
		delay = null;
		reverb = null;
		destination = null;
	}
}

/** Scheduling state belongs to a queue entry, not to the shared buffer. */
class QueuedBuffer {
	public final buffer:BufferHandle;
	public final sampleStart:Int;
	public final endOfStream:Bool;
	public var node:AudioBufferSourceNode;
	public var consumed:Bool = false;
	public var played:Float = 0.;
	public var starts:Float = 0.;
	public var ends:Float = 0.;
	public var pitch:Float = 1.;
	public var onEnded:js.html.Event -> Void;
	public var frames(get, never):Int;

	inline function get_frames()
		return buffer.samples - sampleStart;

	public function new(buffer:BufferHandle, sampleStart:Int, endOfStream:Bool) {
		this.buffer = buffer;
		this.sampleStart = sampleStart;
		this.endOfStream = endOfStream;
	}

	public function position(now:Float):Float {
		if (consumed)
			return frames;

		if (node == null)
			return played;

		return Math.min(frames, played + Math.max(0, now - starts) * pitch * buffer.inst.sampleRate);
	}

	public function refresh(now:Float) {
		if (node != null && now >= ends) {
			consumed = true;
			played = frames;
			cancel();
		}
	}

	public function start(ctx:AudioContext, source:SourceHandle, when:Float):Float {
		cancel();

		if (frames <= played) {
			consumed = true;

			return when;
		}

		starts = when;
		pitch = source.pitch;
		ends = starts + (frames - played) / (buffer.inst.sampleRate * pitch);

		final n = ctx.createBufferSource();
		node = n;
		n.buffer = buffer.inst;
		n.playbackRate.value = pitch;
		onEnded = function(_) {
			if (node != n)
				return;

			consumed = true;
			played = frames;
			cancel();
		};
		n.addEventListener("ended", onEnded);
		n.connect(source.destination);
		n.start(when, (sampleStart + played) / buffer.inst.sampleRate);

		return ends;
	}

	/** Disconnect and stop even when the node has already reached its end. */
	public function cancel() {
		if (node == null)
			return;

		final n = node;
		node = null;

		if (onEnded != null)
			n.removeEventListener("ended", onEnded);

		onEnded = null;
		n.disconnect();
		try n.stop() catch (_:Dynamic) {}
	}

	public function changePitch(source:SourceHandle, now:Float):Float {
		played = position(now);
		starts = now;
		pitch = source.pitch;
		node.playbackRate.setValueAtTime(pitch, now);

		return ends = now + (frames - played) / (buffer.inst.sampleRate * pitch);
	}
}
