import bael.audio.Miniaudio;
import bael.audio.Miniaudio.Buffer;
import bael.audio.Miniaudio.StreamDecoder;

import haxe.io.Bytes;
import haxe.io.BytesOutput;

class AudioSmokeTest {
	static function check(ok:Bool, message:String) {
		if (!ok)
			throw message;
	}

	static function wave():Bytes {
		final out = new BytesOutput();
		out.bigEndian = false;
		out.writeString("RIFF");
		out.writeInt32(36 + 8);
		out.writeString("WAVEfmt ");
		out.writeInt32(16);
		out.writeUInt16(1);
		out.writeUInt16(1);
		out.writeInt32(48000);
		out.writeInt32(96000);
		out.writeUInt16(2);
		out.writeUInt16(16);
		out.writeString("data");
		out.writeInt32(8);

		for (s in [0, 16384, -16384, 8192])
			out.writeInt16(s);

		return out.getBytes();
	}

	static function main() {
		final bytes = wave();
		final decoded = Miniaudio.decodeToPCMFloat(bytes);
		check(decoded != null && decoded.channels == 1 && decoded.sampleRate == 48000 && decoded.samples == 4, "WAV decode");
		check(Math.abs(decoded.bytes.getFloat(4) - 0.5) < 0.0001, "float PCM");

		final buffer = Buffer.fromBytes(bytes);
		check(buffer != null && buffer.lengthSamples == 4, "decoded buffer");
		buffer.dispose();
		buffer.dispose();

		final stream = StreamDecoder.fromReader((pos, count) -> bytes.sub(pos, count), bytes.length);
		check(stream != null && stream.samples == 4, "reader decoder");

		// the callback must survive a full GC while the handle is live
		Miniaudio.gc();

		final pcm = Bytes.alloc(16);
		check(stream.decode(pcm, 0, 0, 4) == 4, "stream decode");
		check(Math.abs(pcm.getFloat(8) + 0.5) < 0.0001, "stream PCM");
		stream.dispose();
		stream.dispose();
		Sys.println("Bael audio decode, buffer disposal, rooted reader and stream PCM checks passed.");
	}
}
