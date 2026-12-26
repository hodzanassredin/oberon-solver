MODULE BbfwOwn;
(* TASK.md 16.6 stage 4 (docs/findings/bbfw_structure.md): document structure as ownership (formal-module.md 15).
	Policy: a View is linear; its owners are the context slots of the containers -- FormModels.StdContext.view,
	StdDocuments.Model.view, TextModels.ViewRef.view -- and the undo state of the operations that replace a view
	(ReplaceViewOp.view/new).  The procedures are copies of active_bb main-obx (types reduced).  Copied verbatim the
	framework code does not pass the Rust-style rules: the swap through a local (`new := op.new; op.new := c.view;
	c.view := new`) has a momentary alias between two owner slots, and NewContext uses the view after moving it into
	the context.  Both are correct (no second owner survives the statement pair); BbfwOwnCanon proves the same
	procedures in the canonical form. *)
	IMPORT F := Formal;

	TYPE
		Context = POINTER TO ABSTRACT RECORD END;
		View = POINTER TO RECORD context: Context END;

		(* FormModels *)
		StdContext = POINTER TO RECORD (Context) l, t, r, b: INTEGER; view: View END;
		FReplaceViewOp = POINTER TO RECORD context: StdContext; view: View END;

		(* StdDocuments *)
		Model = POINTER TO RECORD (Context) view: View END;
		DReplaceViewOp = POINTER TO RECORD model: Model; new: View END;

		(* TextModels *)
		ViewRef = POINTER TO RECORD (Context) w, h: INTEGER; view: View END;
		TReplaceViewOp = POINTER TO RECORD ref: ViewRef; new: View END;

	(* Views.View.InitContext *)
	PROCEDURE (v: View) InitContext (context: Context), NEW;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (context # NIL) & ((v.context = NIL) OR (v.context = context))) END;
		ASSERT(context # NIL, 21);
		ASSERT((v.context = NIL) OR (v.context = context), 22);
		v.context := context
	END InitContext;

	(* FormModels.NewContext (Form/Mod/Models.cp 187): the view is used after it moved into c *)
	PROCEDURE NewContext (view: View; l, t, r, b: INTEGER): StdContext;
		VAR c: StdContext;
	BEGIN
		IF F.check THEN F.Requires((view # NIL) & (view.context = NIL)) END;
		ASSERT(view.context = NIL, 101);
		NEW(c); c.view := view; c.l := l; c.t := t; c.r := r; c.b := b;
		view.InitContext(c);
		RETURN c
	END NewContext;

	(* FormModels.ReplaceViewOp.Do: swap through a local *)
	PROCEDURE (op: FReplaceViewOp) Do, NEW;
		VAR c: StdContext; view: View;
	BEGIN
		IF F.check THEN F.Requires(op.context # NIL) END;
		c := op.context;
		view := c.view;
		c.view := op.view;
		op.view := view
	END Do;

	(* StdDocuments.ReplaceViewOp.Do *)
	PROCEDURE (op: DReplaceViewOp) Do, NEW;
		VAR new: View;
	BEGIN
		IF F.check THEN F.Requires(op.model # NIL) END;
		new := op.new; op.new := op.model.view; op.model.view := new
	END Do;

	(* TextModels.ReplaceViewOp.Do *)
	PROCEDURE (op: TReplaceViewOp) Do, NEW;
		VAR new: View;
	BEGIN
		IF F.check THEN F.Requires(op.ref # NIL) END;
		new := op.new; op.new := op.ref.view; op.ref.view := new
	END Do;

BEGIN
	IF F.check THEN
		F.Linear("View");
		F.Owner("StdContext", "view"); F.Owner("FReplaceViewOp", "view");
		F.Owner("Model", "view"); F.Owner("DReplaceViewOp", "new");
		F.Owner("ViewRef", "view"); F.Owner("TReplaceViewOp", "new")
	END
END BbfwOwn.
