package bael.audio.types;

/** Optional playback requests for the HashLink engine. Zero selects the backend default. **/
typedef EngineConfig = {
	?sampleRate:Int,
	?channels:Int,
	?periodFrames:Int,
	/** Defaults to true. Set false to request the conservative performance profile. **/
	?lowLatency:Bool,
}
