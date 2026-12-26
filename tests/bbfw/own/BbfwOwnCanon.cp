MODULE BbfwOwnCanon;
(* TASK.md 16.6 stage 4 (docs/findings/bbfw_structure.md): the procedures of BbfwOwn in the canonical form of the
	ownership rules (formal-module.md 15) -- same effect, statements reordered: InitContext before the view moves into
	the context; a swap of two owner slots by extraction (read a slot, clear it, then store); a chain op.model.view
	through a local.  Plus the container operations of FormModels: Insert (NewContext + insertion operation) and
	ReplaceView (Form/Mod/Models.cp 259-281).  Proved: every view has exactly one owner -- a context slot or the undo
	state of the operation that replaced it.  Broken twins (FAIL): one view inserted into two containers
	(InsertTwice), a replaced view kept in the context and in the operation (ReplaceKeep), a swap that forgets to
	clear (SwapAlias). *)
	IMPORT F := Formal;

	TYPE
		Context = POINTER TO ABSTRACT RECORD END;
		View = POINTER TO RECORD context: Context END;

		StdContext = POINTER TO RECORD (Context) l, t, r, b: INTEGER; view: View END;
		FReplaceViewOp = POINTER TO RECORD context: StdContext; view: View END;
		FormOp = POINTER TO RECORD ins: StdContext END;

		Model = POINTER TO RECORD (Context) view: View END;
		DReplaceViewOp = POINTER TO RECORD model: Model; new: View END;

	PROCEDURE (v: View) InitContext (context: Context), NEW;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (context # NIL) & ((v.context = NIL) OR (v.context = context))) END;
		v.context := context
	END InitContext;

	(* FormModels.NewContext: InitContext first, then the view moves into c *)
	PROCEDURE NewContext (view: View; l, t, r, b: INTEGER): StdContext;
		VAR c: StdContext;
	BEGIN
		IF F.check THEN F.Requires((view # NIL) & (view.context = NIL)) END;
		NEW(c); c.l := l; c.t := t; c.r := r; c.b := b;
		view.InitContext(c);
		c.view := view;
		RETURN c
	END NewContext;

	(* FormModels.StdModel.Insert: the context goes into the insertion operation (Models.Do) *)
	PROCEDURE Insert (v: View; l, t, r, b: INTEGER): FormOp;
		VAR op: FormOp; c: StdContext;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (v.context = NIL)) END;
		c := NewContext(v, l, t, r, b);
		NEW(op); op.ins := c;
		RETURN op
	END Insert;

	(* FormModels.ReplaceViewOp.Do by extraction *)
	PROCEDURE (op: FReplaceViewOp) Do, NEW;
		VAR c: StdContext; view, new: View;
	BEGIN
		IF F.check THEN F.Requires(op.context # NIL) END;
		c := op.context;
		view := c.view; c.view := NIL;
		new := op.view; op.view := NIL;
		c.view := new;
		op.view := view
	END Do;

	(* StdDocuments.ReplaceViewOp.Do by extraction, the model through a local *)
	PROCEDURE (op: DReplaceViewOp) Do, NEW;
		VAR m: Model; new, old: View;
	BEGIN
		IF F.check THEN F.Requires(op.model # NIL) END;
		m := op.model;
		new := op.new; op.new := NIL;
		old := m.view; m.view := NIL;
		m.view := new;
		op.new := old
	END Do;

	(* FormModels.StdModel.ReplaceView: new shares the context, moves into the operation, Do swaps it in *)
	PROCEDURE ReplaceView (c: StdContext; new: View): FReplaceViewOp;
		VAR op: FReplaceViewOp;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (new # NIL) & ((new.context = NIL) OR (new.context = c))) END;
		new.InitContext(c);
		NEW(op); op.context := c; op.view := new;
		op.Do;
		RETURN op
	END ReplaceView;

	(* clients *)

	PROCEDURE InsertOnce* (v: View): FormOp;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (v.context = NIL)) END;
		RETURN Insert(v, 0, 0, 10, 10)
	END InsertOnce;

	PROCEDURE InsertTwice* (v: View): FormOp;
		VAR op: FormOp;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (v.context = NIL)) END;
		op := Insert(v, 0, 0, 10, 10);
		op := Insert(v, 20, 0, 30, 10);
		RETURN op
	END InsertTwice;

	PROCEDURE ReplaceKeep* (c: StdContext; new: View);
		VAR op: FReplaceViewOp;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (new # NIL)) END;
		NEW(op); op.context := c; op.view := new;
		c.view := new
	END ReplaceKeep;

	PROCEDURE SwapAlias* (op: FReplaceViewOp);
		VAR c: StdContext; view: View;
	BEGIN
		IF F.check THEN F.Requires((op # NIL) & (op.context # NIL)) END;
		c := op.context;
		view := c.view;
		c.view := op.view;
		op.view := view
	END SwapAlias;

BEGIN
	IF F.check THEN
		F.Linear("View");
		F.Owner("StdContext", "view"); F.Owner("FReplaceViewOp", "view");
		F.Owner("Model", "view"); F.Owner("DReplaceViewOp", "new");
		F.Owner("FormOp", "ins")
	END
END BbfwOwnCanon.
