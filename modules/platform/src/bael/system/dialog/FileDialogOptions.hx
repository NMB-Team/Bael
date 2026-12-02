package bael.system.dialog;

typedef FileDialogOptions = {
	?filters:Array<FileDialogFilter>,
	?defaultLocation:String,
	?parent:bael.Window,
	?allowMultiple:Bool
}
