MODULE BbfwFrame;
(* TASK.md 16.6 stage 5 (docs/findings/bbfw_stores.md): Views.Frame lifecycle over the spec-only field obvOpen of
	the stub (scripts/bbfw/specstubs.py patch_frame).  Restore receives an open frame (inherited contract of
	View.Restore); ThisFrame/RootOf give open frames; RemoveFrame closes the removed one.  Proved: Restore, Child,
	Forward, Root, RemoveOther.  FAIL: UseRemoved (frame used after RemoveFrame), Unknown (a frame of unknown state). *)
	IMPORT Views;

	TYPE
		V = POINTER TO RECORD (Views.View) child: Views.View END;

	PROCEDURE (v: V) Restore (f: Views.Frame; l, t, r, b: INTEGER);
		VAR g: Views.Frame;
	BEGIN
		g := Views.ThisFrame(f, v.child);
		IF g # NIL THEN Views.InstallFrame(g, v.child, 0, 0, 0, FALSE) END
	END Restore;

	PROCEDURE Child* (host: Views.Frame; w: Views.View);
		VAR g: Views.Frame; msg: INTEGER;
	BEGIN
		ASSERT((host # NIL) & (host.obvOpen = 1), 20);
		g := Views.ThisFrame(host, w);
		IF g # NIL THEN msg := 0; Views.ForwardCtrlMsg(g, msg) END
	END Child;

	PROCEDURE Forward* (f: Views.Frame);
		VAR msg: INTEGER;
	BEGIN
		ASSERT((f # NIL) & (f.obvOpen = 1), 20);
		msg := 0; Views.ForwardCtrlMsg(f, msg); Views.ForwardCtrlMsg(f, msg)
	END Forward;

	PROCEDURE Root* (f: Views.Frame);
		VAR r: Views.RootFrame; msg: INTEGER;
	BEGIN
		ASSERT((f # NIL) & (f.obvOpen = 1), 20);
		r := Views.RootOf(f); msg := 0; Views.ForwardCtrlMsg(r, msg)
	END Root;

	PROCEDURE RemoveOther* (host: Views.Frame; w: Views.View);
		VAR g: Views.Frame; msg: INTEGER;
	BEGIN
		ASSERT((host # NIL) & (host.obvOpen = 1), 20);
		g := Views.ThisFrame(host, w);
		IF g # NIL THEN Views.RemoveFrame(host, g) END;
		msg := 0; Views.ForwardCtrlMsg(host, msg)
	END RemoveOther;

	PROCEDURE UseRemoved* (host: Views.Frame; w: Views.View);
		VAR g: Views.Frame; msg: INTEGER;
	BEGIN
		ASSERT((host # NIL) & (host.obvOpen = 1), 20);
		g := Views.ThisFrame(host, w);
		IF (g # NIL) & ~(g IS Views.RootFrame) THEN
			Views.RemoveFrame(host, g);
			msg := 0; Views.ForwardCtrlMsg(g, msg)
		END
	END UseRemoved;

	PROCEDURE Unknown* (f: Views.Frame);
		VAR msg: INTEGER;
	BEGIN
		msg := 0; Views.ForwardCtrlMsg(f, msg)
	END Unknown;

END BbfwFrame.
