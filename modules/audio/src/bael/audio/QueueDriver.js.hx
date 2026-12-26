package bael.audio;

import bael.audio.AudioTypes;

import haxe.io.Bytes;

import js.html.audio.*;

import bael.audio.WebDsp.WebDelay;
import bael.audio.WebDsp.WebReverb;
import bael.audio.WebDsp.WebEqualizer;

/** Queued PCM playback on WebAudio. No Nipa or graphics dependency. */
class QueueDriver {
	public final ctx:AudioContext;

	final master:GainNode;
	final sources:Array<SourceHandle> = [];
	final buffers:Array<BufferHandle> = [];
	var disposed = false;
	var hrtfSupported:Null<Bool> = null;

	public function new() {
		ctx = WebContext.get();
		master = WebContext.takeGain();
		master.connect(WebContext.masterGain);
	}

	public inline function getSampleRate():Int
		return Std.int(ctx.sampleRate);

	public inline function hasLowPass():Bool
		return true;

	/** The browser's built-in binaural convolution spatializer. This is
	 * independent of the optional Steam Audio implementation on native. */
	public function hasHrtf():Bool {
		if (hrtfSupported == null) {
			if (disposed)
				return false;

			try {
				final p = ctx.createPanner();
				p.panningModel = HRTF;
				hrtfSupported = p.panningModel == HRTF;
				p.disconnect();
			} catch (_:Dynamic) {
				hrtfSupported = false;
			}
		}

		return hrtfSupported == true;
	}

	public function setMasterVolume(value:Float)
		master.gain.value = Math.max(0, value);

	public function setListenerParams(px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, ux:Float, uy:Float, uz:Float, vx:Float = 0., vy:Float = 0., vz:Float = 0.) {
		ctx.listener.setPosition(px, py, pz);
		ctx.listener.setOrientation(dx, dy, dz, ux, uy, uz);
	}

	function checkSource(source:SourceHandle) {
		if (disposed || source == null || source.disposed || sources.indexOf(source) < 0)
			throw "Invalid audio source";
	}

	function checkBuffer(buffer:BufferHandle) {
		if (disposed || buffer == null || buffer.disposed || buffers.indexOf(buffer) < 0)
			throw "Invalid audio buffer";
	}

	public function createSource():SourceHandle {
		if (disposed)
			throw "Audio driver is disposed";

		final source = new SourceHandle(master);
		sources.push(source);

		return source;
	}

	function refresh(source:SourceHandle) {
		final now = ctx.currentTime;

		for (b in source.buffers)
			b.refresh(now);
	}

	function schedule(source:SourceHandle) {
		if (!source.playing)
			return;

		refresh(source);

		var time:Float = ctx.currentTime;

		for (b in source.buffers) {
			if (b.consumed)
				continue;

			if (b.node != null)
				time = Math.max(time, b.ends);
			else
				time = b.start(ctx, source, time);
		}
	}

	public function playSource(source:SourceHandle) {
		checkSource(source);

		if (!source.playing) {
			source.playing = true;
			schedule(source);
		}
	}

	public function stopSource(source:SourceHandle) {
		checkSource(source);

		final wasPlaying = source.playing;
		resetQueue(source);

		if (wasPlaying)
			source.clearEffectHistory();
	}

	function resetQueue(source:SourceHandle) {
		source.playing = false;
		source.sampleOffset = 0;

		for (b in source.buffers) {
			b.cancel();
			b.consumed = false;
			b.played = 0.;
		}
	}

	public function setSourceVolume(source:SourceHandle, value:Float) {
		checkSource(source);
		source.gain.gain.value = Math.max(0, value);
	}

	public function destroySource(source:SourceHandle) {
		if (source == null || source.disposed)
			return;

		checkSource(source);
		resetQueue(source);

		for (b in source.buffers)
			--b.buffer.refs;
		source.buffers.resize(0);
		source.disposeEffects();
		WebContext.releaseGain(source.gain);
		source.disposed = true;
		sources.remove(source);
	}

	public function createBuffer():BufferHandle {
		if (disposed)
			throw "Audio driver is disposed";

		final b = new BufferHandle();
		buffers.push(b);

		return b;
	}

	public function setBufferData(buffer:BufferHandle, data:Bytes, size:Int, format:SampleFormat, channelCount:Int, samplingRate:Int) {
		checkBuffer(buffer);

		if (buffer.refs != 0)
			throw "Cannot replace a queued audio buffer";

		final bps = switch format {
			case UI8: 1;
			case I16: 2;
			case F32: 4;
		};

		if (data == null
			|| size < 0
			|| size > data.length
			|| channelCount <= 0
			|| samplingRate <= 0
			|| size % (channelCount * bps) != 0)
			throw "Invalid PCM buffer";

		final frames = Std.int(size / (channelCount * bps));

		if (buffer.inst != null
			&& (buffer.inst.length != frames || buffer.inst.numberOfChannels != channelCount || buffer.inst.sampleRate != samplingRate)) {
			WebContext.releaseBuffer(buffer.inst);
			buffer.inst = null;
		}

		buffer.samples = frames;
		buffer.ready = true;

		if (frames == 0)
			return;

		if (buffer.inst == null)
			buffer.inst = WebContext.takeBuffer(channelCount, frames, samplingRate);

		for (c in 0...channelCount) {
			final dest = buffer.inst.getChannelData(c);
			var offset = c * bps;

			for (i in 0...frames) {
				dest[i] = switch format {
					case UI8: (data.get(offset) - 128) / 128.;
					case I16:
						final value = data.getUInt16(offset);
						(value < 32768 ? value : value - 65536) / 32768.;
					case F32: data.getFloat(offset);
				};
				offset += bps * channelCount;
			}
		}
	}

	public function destroyBuffer(buffer:BufferHandle) {
		if (buffer == null || buffer.disposed)
			return;

		checkBuffer(buffer);

		if (buffer.refs != 0)
			throw "Cannot destroy a queued audio buffer";

		WebContext.releaseBuffer(buffer.inst);
		buffer.inst = null;
		buffer.disposed = true;
		buffers.remove(buffer);
	}

	public function queueBuffer(source:SourceHandle, buffer:BufferHandle, sampleStart:Int, endOfStream:Bool) {
		checkSource(source);
		checkBuffer(buffer);

		if (!buffer.ready || sampleStart < 0 || sampleStart > buffer.samples)
			throw "Invalid audio sample offset";

		if (source.buffers.length >= 64)
			throw "Audio queue is full";

		final entry = new QueuedBuffer(buffer, sampleStart, endOfStream);
		++buffer.refs;
		source.buffers.push(entry);
		schedule(source);
	}

	public function unqueueBuffer(source:SourceHandle, buffer:BufferHandle) {
		checkSource(source);
		checkBuffer(buffer);

		if (source.buffers.length == 0 || source.buffers[0].buffer != buffer)
			throw "Audio buffers must be unqueued in FIFO order";

		refresh(source);

		if (source.playing && !source.buffers[0].consumed)
			throw "Audio buffer has not been processed";

		final b = source.buffers.shift();
		b.cancel();
		--buffer.refs;

		if (b.endOfStream || !source.playing)
			source.sampleOffset = 0;
		else
			source.sampleOffset += b.frames;
	}

	public function getProcessedBuffers(source:SourceHandle):Int {
		checkSource(source);
		refresh(source);

		var count = 0;

		for (b in source.buffers) {
			if (!b.consumed)
				break;

			++count;
		}

		return count;
	}

	public function getPlayedSampleCount(source:SourceHandle):Int {
		checkSource(source);

		if (!source.playing)
			return 0;

		refresh(source);

		var count = source.sampleOffset;

		for (b in source.buffers) {
			count += Std.int(b.position(ctx.currentTime));

			if (!b.consumed)
				break;
		}

		return count;
	}

	public function setSourcePitch(source:SourceHandle, value:Float) {
		checkSource(source);

		if (!Math.isFinite(value) || value < .001 || value > 32.)
			throw "Invalid audio pitch";

		if (source.pitch == value)
			return;

		refresh(source);
		source.pitch = value;

		final now = ctx.currentTime;
		var next = now;

		for (b in source.buffers) {
			if (b.consumed || b.node == null)
				continue;

			if (b.starts <= now)
				next = b.changePitch(source, now);
			else
				next = b.start(ctx, source, next);
		}
	}

	public function setSourceSpatialization(source:SourceHandle, enabled:Bool, px:Float, py:Float, pz:Float, dx:Float, dy:Float, dz:Float, rolloff:Float, refDist:Float, maxDist:Float, vx:Float = 0., vy:Float = 0., vz:Float = 0.) {
		checkSource(source);

		if (!enabled) {
			if (source.panner != null) {
				source.panner.disconnect();
				source.panner = null;
				source.reconnect();
			}

			return;
		}

		if (source.panner == null) {
			source.panner = ctx.createPanner();

			if (source.hrtf)
				source.panner.panningModel = HRTF;

			source.reconnect();
		}

		final p = source.panner;
		p.setPosition(px, py, pz);
		p.setOrientation(dx, dy, dz);
		p.rolloffFactor = Math.max(0, rolloff);
		p.refDistance = Math.max(.0001, refDist);
		p.maxDistance = Math.max(p.refDistance, maxDist);
	}

	public function setSourceLowPass(source:SourceHandle, enabled:Bool, gainHF:Float) {
		checkSource(source);

		if (!enabled) {
			if (source.lowPass != null) {
				source.lowPass.disconnect();
				source.lowPass = null;
				source.reconnect();
			}

			return;
		}

		if (source.lowPass == null) {
			source.lowPass = ctx.createBiquadFilter();
			source.lowPass.type = LOWPASS;
			source.reconnect();
		}

		final max = ctx.sampleRate / 2;
		final min = Math.min(40., max);
		source.lowPass.frequency.value = min * Math.pow(max / min, Math.max(0, Math.min(1, gainHF)));
	}

	/** Select the HRTF spatializer without changing whether the source is
	 * spatialized. The requested model is retained for later spatialization. */
	public function setSourceHrtf(source:SourceHandle, enabled:Bool):Bool {
		checkSource(source);

		if (enabled && !hasHrtf())
			return false;

		if (source.hrtf == enabled)
			return true;

		if (source.panner != null) {
			try {
				source.panner.panningModel = enabled ? HRTF : EQUALPOWER;
			} catch (_:Dynamic) {
				return false;
			}
		}

		source.hrtf = enabled;

		return true;
	}

	public function setSourceHighPass(source:SourceHandle, enabled:Bool, cutoffHz:Float, q:Float) {
		checkSource(source);

		if (!enabled) {
			if (source.highPass != null) {
				source.highPass.disconnect();
				source.highPass = null;
				source.reconnect();
			}

			return;
		}

		if (source.highPass == null) {
			source.highPass = ctx.createBiquadFilter();
			source.highPass.type = HIGHPASS;
			WebDsp.highPass(source.highPass, cutoffHz, q);
			source.reconnect();
		} else
			WebDsp.highPass(source.highPass, cutoffHz, q);
	}

	public function setSourceEqualizer(source:SourceHandle, enabled:Bool, lowGainDb:Float, midGainDb:Float, highGainDb:Float, lowHz:Float, midHz:Float, highHz:Float, midQ:Float) {
		checkSource(source);

		if (!enabled) {
			if (source.equalizer != null) {
				source.equalizer.dispose();
				source.equalizer = null;
				source.reconnect();
			}

			return;
		}

		if (source.equalizer == null) {
			source.equalizer = new WebEqualizer(ctx);
			source.equalizer.set(lowGainDb, midGainDb, highGainDb, lowHz, midHz, highHz, midQ);
			source.reconnect();
		} else
			source.equalizer.set(lowGainDb, midGainDb, highGainDb, lowHz, midHz, highHz, midQ);
	}

	public function setSourceDelay(source:SourceHandle, enabled:Bool, seconds:Float, feedback:Float, wet:Float) {
		checkSource(source);

		if (!enabled) {
			if (source.delay != null) {
				source.delay.dispose();
				source.delay = null;
				source.reconnect();
			}

			return;
		}

		if (source.delay == null) {
			source.delay = new WebDelay(ctx);
			source.delay.set(seconds, feedback, wet);
			source.reconnect();
		} else
			source.delay.set(seconds, feedback, wet);
	}

	public function setSourceReverb(source:SourceHandle, enabled:Bool, wet:Float, decaySeconds:Float, damping:Float, preDelaySeconds:Float, roomSize:Float) {
		checkSource(source);

		if (!enabled) {
			if (source.reverb != null) {
				source.reverb.dispose();
				source.reverb = null;
				source.reconnect();
			}

			return;
		}

		if (source.reverb == null) {
			source.reverb = new WebReverb(ctx);
			source.reverb.set(wet, decaySeconds, damping, preDelaySeconds, roomSize);
			source.reconnect();
		} else
			source.reverb.set(wet, decaySeconds, damping, preDelaySeconds, roomSize);
	}

	public function update() {}

	public function dispose() {
		if (disposed)
			return;

		while (sources.length > 0)
			destroySource(sources[sources.length - 1]);

		while (buffers.length > 0)
			destroyBuffer(buffers[buffers.length - 1]);
		WebContext.releaseGain(master);
		disposed = true;
	}
}
