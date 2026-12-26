MODULE BbfwUndo;
(* TASK.md 16.6 stage 3 (docs/findings/bbfw_undo.md): Stores.Operation.Do is its own inverse -- `op.Do; op.Do` leaves
	the model and the operation as they were.  The Do bodies are copies of active_bb main-obx (only the types are
	reduced to the fields Do touches; framework notifications -- Models.Broadcast, Views.Update, Views.Domaincast --
	are Notify: an update message is not allowed to change the model, framework rule, trusted).  Each XTwice
	snapshots the abstract state (the fields of the model the op changes and the op's undo state) in locals and
	asserts it after two Do; BadResizeTwice -- broken twin, FAIL.  Version counters (TextModels era) are left out of the abstract state on purpose: they
	only grow. *)
	IMPORT F := Formal;

	CONST
		kind = 0; cmd = 1; close = 2;	(* StdLinks Prop.valid *)

	TYPE
		Chars = POINTER TO ARRAY OF CHAR;
		View = POINTER TO EXTENSIBLE RECORD END;
		Operation = POINTER TO ABSTRACT RECORD END;

		(* TextModels *)
		ViewRef = POINTER TO RECORD w, h: INTEGER; view: View END;
		Text = POINTER TO RECORD era: INTEGER END;
		ResizeViewOp = POINTER TO RECORD (Operation) text: Text; pos: INTEGER; ref: ViewRef; w, h: INTEGER END;
		TReplaceViewOp = POINTER TO RECORD (Operation) text: Text; pos: INTEGER; ref: ViewRef; new: View END;

		(* FormModels *)
		StdContext = POINTER TO RECORD l, t, r, b: INTEGER; view: View END;
		ResizeOp = POINTER TO RECORD (Operation) context: StdContext; l, t, r, b: INTEGER END;
		FReplaceViewOp = POINTER TO RECORD (Operation) context: StdContext; view: View END;

		(* StdDocuments *)
		Document = POINTER TO RECORD pw, ph, pl, pt, pr, pb: INTEGER; decorate: BOOLEAN END;
		Model = POINTER TO RECORD l, t, r, b: INTEGER; doc: Document; view: View END;
		SetRectOp = POINTER TO RECORD (Operation) model: Model; w, h: INTEGER END;
		SetPageOp = POINTER TO RECORD (Operation) d: Document; pw, ph, pl, pt, pr, pb: INTEGER; decorate: BOOLEAN END;
		DReplaceViewOp = POINTER TO RECORD (Operation) model: Model; new: View END;

		(* StdLinks *)
		Link = POINTER TO RECORD (View) leftSide: BOOLEAN; cmd: Chars; close: INTEGER END;
		Target = POINTER TO RECORD (View) leftSide: BOOLEAN; ident: Chars END;
		ChangeAttrOp = POINTER TO RECORD (Operation) v: View; cmd: Chars; close: INTEGER; valid: SET END;

		(* broken twin: Do sets the new state but does not keep the old one *)
		BadResizeOp = POINTER TO RECORD (Operation) context: StdContext; l, t, r, b: INTEGER END;

	PROCEDURE (op: Operation) Do, NEW, ABSTRACT;

	(* update notification: no effect on the abstract state (framework rule, trusted) *)
	PROCEDURE Notify;
	END Notify;

	(* TextModels.ResizeViewOp.Do (Text/Mod/Models.cp) *)
	PROCEDURE (op: ResizeViewOp) Do;
		VAR r: ViewRef; w, h: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((op.ref # NIL) & (op.text # NIL) & (op.text.era < 7FFFFFFFH)) END;
		r := op.ref;
		w := op.w; h := op.h;  op.w := r.w; op.h := r.h;  r.w := w; r.h := h;
		INC(op.text.era);
		Notify
	END Do;

	(* TextModels.ReplaceViewOp.Do *)
	PROCEDURE (op: TReplaceViewOp) Do;
		VAR new: View;
	BEGIN
		IF F.check THEN F.Requires((op.ref # NIL) & (op.text # NIL) & (op.text.era < 7FFFFFFFH)) END;
		new := op.new; op.new := op.ref.view; op.ref.view := new;
		INC(op.text.era);
		Notify
	END Do;

	(* FormModels.ResizeOp.Do (Form/Mod/Models.cp) *)
	PROCEDURE (op: ResizeOp) Do;
		VAR c: StdContext; l, t, r, b: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(op.context # NIL) END;
		c := op.context;
		l := c.l; t := c.t; r := c.r; b := c.b;
		Notify;
		c.l := op.l; c.t := op.t; c.r := op.r; c.b := op.b;
		Notify;
		op.l := l; op.t := t; op.r := r; op.b := b
	END Do;

	(* FormModels.ReplaceViewOp.Do *)
	PROCEDURE (op: FReplaceViewOp) Do;
		VAR c: StdContext; view: View;
	BEGIN
		IF F.check THEN F.Requires(op.context # NIL) END;
		c := op.context;
		view := c.view;
		c.view := op.view;
		Notify;
		op.view := view
	END Do;

	(* StdDocuments.SetRectOp.Do (Std/Mod/Documents.cp) *)
	PROCEDURE (op: SetRectOp) Do;
		VAR m: Model; w, h: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((op.model # NIL) & (op.model.l >= 0) & (op.model.t >= 0) & (op.model.r >= op.model.l) & (op.model.b >= op.model.t) & (op.w >= 0) & (op.h >= 0) & (op.model.l <= 7FFFFFFFH - op.w) & (op.model.t <= 7FFFFFFFH - op.h)) END;
		m := op.model;
		w := m.r - m.l; h := m.b - m.t;
		m.r := m.l + op.w; m.b := m.t + op.h;
		op.w := w; op.h := h;
		Notify
	END Do;

	(* StdDocuments.SetPageOp.Do *)
	PROCEDURE (op: SetPageOp) Do;
		VAR d: Document; pw, ph, pl, pt, pr, pb: INTEGER; decorate: BOOLEAN;
	BEGIN
		IF F.check THEN F.Requires(op.d # NIL) END;
		d := op.d;
		pw := d.pw; ph := d.ph; pl := d.pl; pt := d.pt; pr := d.pr; pb := d.pb;
		decorate := d.decorate;
		d.pw := op.pw; d.ph := op.ph; d.pl := op.pl; d.pt := op.pt; d.pr := op.pr; d.pb := op.pb;
		d.decorate := op.decorate;
		op.pw := pw; op.ph := ph; op.pl := pl; op.pt := pt; op.pr := pr; op.pb := pb;
		op.decorate := decorate;
		Notify
	END Do;

	(* StdDocuments.ReplaceViewOp.Do *)
	PROCEDURE (op: DReplaceViewOp) Do;
		VAR new: View;
	BEGIN
		IF F.check THEN F.Requires(op.model # NIL) END;
		new := op.new; op.new := op.model.view; op.model.view := new;
		Notify
	END Do;

	(* StdLinks.ChangeAttrOp.Do (Std/Mod/Links.cp) *)
	PROCEDURE (op: ChangeAttrOp) Do;
		VAR v: View; s: Chars; c: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((op.v # NIL) & ((op.v IS Link) OR (op.v IS Target))) END;
		v := op.v;
		WITH
		| v: Link DO
			IF cmd IN op.valid THEN s := op.cmd; op.cmd := v.cmd; v.cmd := s END;
			IF close IN op.valid THEN c := op.close; op.close := v.close; v.close := c END
		| v: Target DO
			IF cmd IN op.valid THEN s := op.cmd; op.cmd := v.ident; v.ident := s END
		END
	END Do;

	PROCEDURE (op: BadResizeOp) Do;
		VAR c: StdContext;
	BEGIN
		IF F.check THEN F.Requires(op.context # NIL) END;
		c := op.context;
		c.l := op.l; c.t := op.t; c.r := op.r; c.b := op.b;
		Notify
	END Do;

	(* Do; Do = identity *)

	PROCEDURE ResizeViewTwice* (op: ResizeViewOp);
		VAR rw, rh, w, h: INTEGER;
	BEGIN
		ASSERT((op # NIL) & (op.ref # NIL) & (op.text # NIL) & (op.text.era < MAX(INTEGER) - 1), 20);
		rw := op.ref.w; rh := op.ref.h; w := op.w; h := op.h;
		op.Do; op.Do;
		ASSERT((op.ref.w = rw) & (op.ref.h = rh) & (op.w = w) & (op.h = h), 100)
	END ResizeViewTwice;

	PROCEDURE TReplaceViewTwice* (op: TReplaceViewOp);
		VAR v, n: View;
	BEGIN
		ASSERT((op # NIL) & (op.ref # NIL) & (op.text # NIL) & (op.text.era < MAX(INTEGER) - 1), 20);
		v := op.ref.view; n := op.new;
		op.Do; op.Do;
		ASSERT((op.ref.view = v) & (op.new = n), 100)
	END TReplaceViewTwice;

	PROCEDURE ResizeTwice* (op: ResizeOp);
		VAR l, t, r, b, ol, ot, or, ob: INTEGER;
	BEGIN
		ASSERT((op # NIL) & (op.context # NIL), 20);
		l := op.context.l; t := op.context.t; r := op.context.r; b := op.context.b;
		ol := op.l; ot := op.t; or := op.r; ob := op.b;
		op.Do; op.Do;
		ASSERT((op.context.l = l) & (op.context.t = t) & (op.context.r = r) & (op.context.b = b), 100);
		ASSERT((op.l = ol) & (op.t = ot) & (op.r = or) & (op.b = ob), 101)
	END ResizeTwice;

	PROCEDURE FReplaceViewTwice* (op: FReplaceViewOp);
		VAR v, n: View;
	BEGIN
		ASSERT((op # NIL) & (op.context # NIL), 20);
		v := op.context.view; n := op.view;
		op.Do; op.Do;
		ASSERT((op.context.view = v) & (op.view = n), 100)
	END FReplaceViewTwice;

	(* the width/height of the model rectangle are restored, not r/b themselves: Do keeps l/t, so r/b come back
		as soon as no overflow happens (r - l, b - t, l + w, t + h representable) *)
	PROCEDURE SetRectTwice* (op: SetRectOp);
		VAR m: Model; r, b, w, h: INTEGER;
	BEGIN
		ASSERT((op # NIL) & (op.model # NIL) & (op.model.l >= 0) & (op.model.t >= 0) & (op.model.r >= op.model.l)
			& (op.model.b >= op.model.t) & (op.w >= 0) & (op.h >= 0)
			& (op.model.l <= MAX(INTEGER) - op.w) & (op.model.t <= MAX(INTEGER) - op.h), 20);
		m := op.model;
		r := m.r; b := m.b; w := op.w; h := op.h;
		op.Do; op.Do;
		ASSERT((m.r = r) & (m.b = b) & (op.w = w) & (op.h = h), 100)
	END SetRectTwice;

	PROCEDURE SetPageTwice* (op: SetPageOp);
		VAR d: Document; pw, ph, pl, pt, pr, pb, opw, oph, opl, opt, opr, opb: INTEGER; dec, odec: BOOLEAN;
	BEGIN
		ASSERT((op # NIL) & (op.d # NIL), 20);
		d := op.d;
		pw := d.pw; ph := d.ph; pl := d.pl; pt := d.pt; pr := d.pr; pb := d.pb; dec := d.decorate;
		opw := op.pw; oph := op.ph; opl := op.pl; opt := op.pt; opr := op.pr; opb := op.pb; odec := op.decorate;
		op.Do; op.Do;
		ASSERT((d.pw = pw) & (d.ph = ph) & (d.pl = pl) & (d.pt = pt) & (d.pr = pr) & (d.pb = pb) & (d.decorate = dec), 100);
		ASSERT((op.pw = opw) & (op.ph = oph) & (op.pl = opl) & (op.pt = opt) & (op.pr = opr) & (op.pb = opb)
			& (op.decorate = odec), 101)
	END SetPageTwice;

	PROCEDURE DReplaceViewTwice* (op: DReplaceViewOp);
		VAR v, n: View;
	BEGIN
		ASSERT((op # NIL) & (op.model # NIL), 20);
		v := op.model.view; n := op.new;
		op.Do; op.Do;
		ASSERT((op.model.view = v) & (op.new = n), 100)
	END DReplaceViewTwice;

	PROCEDURE LinkTwice* (op: ChangeAttrOp; v: Link);
		VAR s, os: Chars; c, oc: INTEGER;
	BEGIN
		ASSERT((op # NIL) & (v # NIL) & (op.v = v), 20);
		s := v.cmd; c := v.close; os := op.cmd; oc := op.close;
		op.Do; op.Do;
		ASSERT((v.cmd = s) & (v.close = c) & (op.cmd = os) & (op.close = oc), 100)
	END LinkTwice;

	PROCEDURE TargetTwice* (op: ChangeAttrOp; v: Target);
		VAR s, os: Chars;
	BEGIN
		ASSERT((op # NIL) & (v # NIL) & (op.v = v), 20);
		s := v.ident; os := op.cmd;
		op.Do; op.Do;
		ASSERT((v.ident = s) & (op.cmd = os), 100)
	END TargetTwice;

	PROCEDURE BadResizeTwice* (op: BadResizeOp);
		VAR l: INTEGER;
	BEGIN
		ASSERT((op # NIL) & (op.context # NIL), 20);
		l := op.context.l;
		op.Do; op.Do;
		ASSERT(op.context.l = l, 110)
	END BadResizeTwice;

END BbfwUndo.
