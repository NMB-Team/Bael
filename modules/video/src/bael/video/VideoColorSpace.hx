package bael.video;

/** Video YUV matrix coefficients as identified by FFmpeg. **/
enum abstract VideoColorSpace(Int) from Int to Int {
	final RGB = 0;
	final BT709 = 1;
	final Unspecified = 2;
	final FCC = 4;
	final BT470BG = 5;
	final SMPTE170M = 6;
	final SMPTE240M = 7;
	final BT2020NCL = 9;
	final BT2020CL = 10;
}
