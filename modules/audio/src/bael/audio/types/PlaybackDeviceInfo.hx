package bael.audio.types;

/** Playback settings negotiated when the HashLink engine opened its device. **/
typedef PlaybackDeviceInfo = {
	final backend:String;
	final name:Null<String>;
	final sampleRate:Int;
	final channels:Int;
	final engineSampleRate:Int;
	final engineChannels:Int;
	final periodFrames:Int;
	final periodCount:Int;
	final periodMilliseconds:Float;

	/** Nominal backend buffer duration when known. Actual output delay varies. **/
	final estimatedOutputLatencyMilliseconds:Null<Float>;

	final usedDefaults:Bool;
	final isNullBackend:Bool;
}
