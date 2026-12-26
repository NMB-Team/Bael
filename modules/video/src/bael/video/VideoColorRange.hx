package bael.video;

/** Video YUV sample range. **/
enum abstract VideoColorRange(Int) from Int to Int {
	final Unspecified = 0;
	final Limited = 1;
	final Full = 2;
}
