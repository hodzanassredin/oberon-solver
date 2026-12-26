MODULE ObvSemDump;
(** Каноническая печать результата семантического анализа — побайтно как
	oberon_verifier/semdump.py (dump_module); формат описан там. *)

	IMPORT ObvStr, ObvMap, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvRoles, ObvSema;

	TYPE
		Builder = ObvStr.Builder;
		Str = ObvStr.Str;

		Clause* = POINTER TO RECORD proc*, role*, text*, reason*: Str; line*: INTEGER END;	(** pure.ClauseNote *)
		Loop* = POINTER TO RECORD	(** pure.LoopInfo *)
			proc*: Str; stmt*: A.Stmt; candidates*: A.Names; chosen*: Str
		END;
		PureInfo* = POINTER TO RECORD
			clauses*: A.List;	(** Clause *)
			linkTypes*, linkProcs*: A.Names;
			loops*: A.List;	(** Loop *)
			helpers*: ObvMap.Map
		END;

	PROCEDURE NewPureInfo* (): PureInfo;
		VAR p: PureInfo;
	BEGIN
		NEW(p); p.clauses := A.NewList(); p.linkTypes := A.NewNames(); p.linkProcs := A.NewNames();
		p.loops := A.NewList(); p.helpers := C.NewSet();
		RETURN p
	END NewPureInfo;

	PROCEDURE Src* (e: A.Expr; b: Builder);
	(** _src: выражение в полных скобках; old(..), result, множества, REAL *)
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN b.Add("<none>"); RETURN END;
		WITH e: A.IntLit DO
			IF e.value < 0 THEN b.Char("("); b.Int(e.value); b.Char(")") ELSE b.Int(e.value) END
		| e: A.BoolLit DO IF e.value THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		| e: A.CharLit DO b.Char("0"); b.Hex(e.value, FALSE, 1); b.Char("X")
		| e: A.StrLit DO b.Char('"'); b.AddStr(e.value); b.Char('"')
		| e: A.RealLit DO b.AddStr(e.text)
		| e: A.Ident DO b.AddStr(e.name)
		| e: A.NilLit DO b.Add("NIL")
		| e: A.ResultExpr DO b.Add("result")
		| e: A.OldExpr DO b.Add("old("); Src(e.inner, b); b.Char(")")
		| e: A.Field DO Src(e.base, b); b.Char("."); b.AddStr(e.name)
		| e: A.Index DO Src(e.base, b); b.Char("["); Src(e.index, b); b.Char("]")
		| e: A.TypeGuard DO Src(e.base, b); b.Char("("); b.AddStr(e.typeName); b.Char(")")
		| e: A.Deref DO Src(e.base, b); b.Char("^")
		| e: A.CallExpr DO
			Src(e.callee, b); b.Char("(");
			FOR i := 0 TO e.args.len - 1 DO IF i > 0 THEN b.Add(", ") END; Src(e.args.Get(i)(A.Expr), b) END;
			b.Char(")")
		| e: A.BinOp DO b.Char("("); Src(e.left, b); b.Char(" "); b.AddStr(e.op); b.Char(" "); Src(e.right, b); b.Char(")")
		| e: A.UnOp DO b.Char("("); b.AddStr(e.op); b.Char("("); Src(e.operand, b); b.Add("))")
		| e: A.QuantExpr DO
			b.Char("("); IF e.kind^ = "forall" THEN b.Add("FORALL ") ELSE b.Add("EXISTS ") END;
			FOR i := 0 TO e.vars.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.AddStr(e.vars.Get(i)) END;
			b.Add(": "); Src(e.domain, b); b.Add(" -> "); Src(e.body, b); b.Char(")")
		| e: A.SetLit DO
			b.Char("{");
			FOR i := 0 TO e.elements.len - 1 DO
				IF i > 0 THEN b.Add(", ") END;
				se := e.elements.Get(i)(A.SetElem); Src(se.first, b);
				IF se.last # NIL THEN b.Add(".."); Src(se.last, b) END
			END;
			b.Char("}")
		ELSE b.Add("<?>")
		END
	END Src;

	PROCEDURE Sig (params: A.List; ret: T.Type; b: Builder);
		VAR i: INTEGER; p: T.Param;
	BEGIN
		b.Char("(");
		FOR i := 0 TO params.len - 1 DO
			IF i > 0 THEN b.Add("; ") END;
			p := params.Get(i)(T.Param);
			IF p.byVar THEN b.Add("VAR ") END;
			b.AddStr(p.name); b.Add(": "); T.Ref(p.type, b)
		END;
		b.Char(")");
		IF ret # NIL THEN b.Add(": "); T.Ref(ret, b) END
	END Sig;

	PROCEDURE Desc (t: T.Type; b: Builder);
		VAR i: INTEGER; f: T.Field;
	BEGIN
		WITH t: T.Record DO
			b.Add("RECORD "); b.AddStr(t.name);
			IF t.base # NIL THEN b.Add(" ("); b.AddStr(t.base.name); b.Char(")") END;
			FOR i := 0 TO t.fields.len - 1 DO
				f := t.fields.Get(i)(T.Field); b.Char(" "); b.AddStr(f.name); b.Add(": "); T.Ref(f.type, b); b.Char(";")
			END;
			b.Add(" END")
		| t: T.Pointer DO
			b.Add("POINTER "); b.AddStr(t.name); b.Add(" TO ");
			IF t.target # NIL THEN b.AddStr(t.target.name) ELSE b.Char("?") END
		| t: T.Proc DO b.Add("PROCEDURE "); b.AddStr(t.name); Sig(t.params, t.ret, b)
		| t: T.Unsupported DO b.Add("UNSUPPORTED "); b.AddStr(t.name); b.Add(": "); b.AddStr(t.reason)
		ELSE T.Ref(t, b)
		END
	END Desc;

	PROCEDURE Value (cv: C.ConstValue; b: Builder);
	BEGIN
		CASE cv.type.kind OF
		| T.bool: IF cv.int # 0 THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		| T.real: b.Add("<real>")
		| T.string: b.Repr(cv.str^)
		ELSE b.Int(cv.int)
		END
	END Value;

	PROCEDURE Ln (b: Builder);
	BEGIN
		b.Char(0AX)
	END Ln;

	PROCEDURE Pos (line, col: INTEGER; b: Builder);
	BEGIN
		b.Int(line); b.Char(":"); b.Int(col)
	END Pos;

	PROCEDURE Rest (l: A.List; from: INTEGER): A.List;
		VAR r: A.List; i: INTEGER;
	BEGIN
		r := A.NewList(); FOR i := from TO l.len - 1 DO r.Add(l.Get(i)) END;
		RETURN r
	END Rest;

	PROCEDURE Roles (stmts: A.List; IN indent: ARRAY OF CHAR; b: Builder);
		VAR i, j, n: INTEGER; s: A.Stmt; role: ARRAY 32 OF CHAR; lead, body: A.List; ann: A.LoopAnnotation;
			kind: ARRAY 8 OF CHAR; deeper: ARRAY 256 OF CHAR; a: A.Assert;
	BEGIN
		deeper := indent$; j := 0; WHILE deeper[j] # 0X DO INC(j) END; deeper[j] := " "; deeper[j + 1] := " "; deeper[j + 2] := 0X;
		FOR i := 0 TO stmts.len - 1 DO
			s := stmts.Get(i)(A.Stmt);
			IF s IS A.Assert THEN
				a := s(A.Assert);
				IF a.tag = NIL THEN role := "check" ELSE ObvRoles.RoleName(ObvRoles.TagRole(a.tag^), role) END;
				b.Add(indent); b.Add("assert "); Pos(a.line, a.col, b); b.Char(" "); b.Add(role); Ln(b)
			ELSIF (s IS A.While) OR (s IS A.Repeat) OR (s IS A.For) THEN
				ann := NIL;
				IF s IS A.While THEN kind := "WHILE"; body := s(A.While).body; ann := s(A.While).loopAnnotation
				ELSIF s IS A.Repeat THEN kind := "REPEAT"; body := s(A.Repeat).body; ann := s(A.Repeat).loopAnnotation
				ELSE kind := "FOR"; body := s(A.For).body; ann := s(A.For).loopAnnotation
				END;
				lead := ObvRoles.LeadingInvariants(body);
				n := lead.len; IF ann # NIL THEN INC(n, ann.invariants.len) END;
				b.Add(indent); b.Add("loop "); b.Add(kind); b.Char(" "); Pos(s.line, s.col, b); b.Add(" invariants "); b.Int(n);
				IF (ann # NIL) & (ann.variant # NIL) THEN b.Add(" decreases "); Src(ann.variant, b) END;
				Ln(b);
				FOR j := 0 TO lead.len - 1 DO
					a := lead.Get(j)(A.Assert);
					b.Add(indent); b.Add("  assert "); Pos(a.line, a.col, b); b.Add(" loop invariant"); Ln(b)
				END;
				IF ann # NIL THEN
					FOR j := 0 TO ann.invariants.len - 1 DO
						b.Add(indent); b.Add("  ghost invariant "); Src(ann.invariants.Get(j)(A.Expr), b); Ln(b)
					END
				END;
				Roles(Rest(body, lead.len), deeper, b)
			ELSIF s IS A.If THEN
				FOR j := 0 TO s(A.If).branches.len - 1 DO Roles(s(A.If).branches.Get(j)(A.IfBranch).body, indent, b) END;
				Roles(s(A.If).elseBody, indent, b)
			ELSIF s IS A.Case THEN
				FOR j := 0 TO s(A.Case).branches.len - 1 DO Roles(s(A.Case).branches.Get(j)(A.CaseBranch).body, indent, b) END;
				Roles(s(A.Case).elseBody, indent, b)
			END
		END
	END Roles;

	PROCEDURE Flag (b: Builder; IN f: ARRAY OF CHAR);
	BEGIN
		b.Add(" ["); b.Add(f); b.Char("]")
	END Flag;

	PROCEDURE Dump* (info: ObvSema.ModuleInfo; pure: PureInfo; b: Builder);
		VAR i, j: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT; alias: Str; p: C.ProcInfo; prm: T.Param;
			lv: C.VarInfo; names: A.Names; fn: C.SpecFunction; lm: ObvSema.Lemma; inv: ObvSema.InvariantInfo; oi: ObvSema.ObjectInvariant;
			g: ObvSema.GhostOwner; cl: Clause; lp: Loop;
	BEGIN
		b.Add("module "); b.AddStr(info.name); Ln(b);
		IF pure # NIL THEN
			FOR i := 0 TO pure.linkTypes.len - 1 DO
				b.Add("pure link "); b.AddStr(pure.linkTypes.Get(i)); b.Char(" "); b.AddStr(pure.linkProcs.Get(i)); Ln(b)
			END;
			FOR i := 0 TO pure.clauses.len - 1 DO
				cl := pure.clauses.Get(i)(Clause);
				b.Add("pure clause "); b.AddStr(cl.proc); b.Char(" "); b.Int(cl.line); b.Char(" "); b.AddStr(cl.role); b.Add(": ");
				b.AddStr(cl.text);
				IF (cl.reason # NIL) & (cl.reason^ # "") THEN b.Add(" ("); b.AddStr(cl.reason); b.Char(")") END;
				Ln(b)
			END;
			FOR i := 0 TO pure.loops.len - 1 DO
				lp := pure.loops.Get(i)(Loop);
				b.Add("pure loop "); b.AddStr(lp.proc); b.Char(" "); Pos(lp.stmt.line, lp.stmt.col, b); b.Add(" [");
				FOR j := 0 TO lp.candidates.len - 1 DO IF j > 0 THEN b.Add(" | ") END; b.AddStr(lp.candidates.Get(j)) END;
				b.Add("] chosen ");
				IF lp.chosen # NIL THEN b.AddStr(lp.chosen) ELSE b.Add("<none>") END;
				Ln(b)
			END
		END;
		FOR i := 0 TO info.imports.len - 1 DO
			alias := info.imports.Get(i); b.Add("import "); b.AddStr(alias);
			IF alias^ = "SYSTEM" THEN b.Add(" system")
			ELSIF info.opaqueImports.Has(alias^) THEN b.Add(" opaque")
			ELSE b.Add(" stub")
			END;
			Ln(b)
		END;
		FOR i := 0 TO info.stubNotes.len - 1 DO b.Add("note: "); b.AddStr(info.stubNotes.Get(i)(T.Name).s); Ln(b) END;
		FOR i := 0 TO info.constants.Slots() - 1 DO
			IF info.constants.At(i, key, v, x) THEN
				b.Add("const "); b.Add(key^); b.Add(": "); b.AddStr(v(C.ConstValue).type.name); b.Add(" = ");
				Value(v(C.ConstValue), b); Ln(b)
			END
		END;
		FOR i := 0 TO info.types.Slots() - 1 DO
			IF info.types.At(i, key, v, x) THEN b.Add("type "); b.Add(key^); b.Add(" = "); Desc(v(T.Type), b); Ln(b) END
		END;
		FOR i := 0 TO info.globals.Slots() - 1 DO
			IF info.globals.At(i, key, v, x) THEN b.Add("var "); b.Add(key^); b.Add(": "); T.Ref(v(C.VarInfo).type, b); Ln(b) END
		END;
		FOR i := 0 TO info.importedVars.Slots() - 1 DO
			IF info.importedVars.At(i, key, v, x) THEN
				b.Add("import var "); b.Add(key^); b.Add(": "); T.Ref(v(C.VarInfo).type, b); Ln(b)
			END
		END;
		FOR i := 0 TO info.procs.Slots() - 1 DO
			IF info.procs.At(i, key, v, x) THEN
				p := v(C.ProcInfo);
				b.Add("proc "); b.Add(key^);
				IF (p.sourceName # NIL) & (p.sourceName^ # "") & (p.sourceName^ # key^) THEN
					b.Add(" [source "); b.AddStr(p.sourceName); b.Char("]")
				END;
				IF p.parent # NIL THEN b.Add(" [parent "); b.AddStr(p.parent); b.Char("]") END;
				IF p.exported THEN Flag(b, "exported") END;
				IF p.escapes THEN Flag(b, "escapes") END;
				IF (p.exported OR p.escapes) & ~p.isImported & ~p.isModuleBody THEN Flag(b, "entry") END;
				IF p.isImported THEN Flag(b, "imported") END;
				IF p.opaque THEN Flag(b, "opaque") END;
				IF info.helperProcs.Has(key^) THEN Flag(b, "helper") END;
				IF info.invariantProcs.Has(key^) THEN Flag(b, "invariant") END;
				Ln(b);
				FOR j := 0 TO p.params.len - 1 DO
					prm := p.params.Get(j)(T.Param);
					b.Add("  param "); IF prm.byVar THEN b.Add("VAR ") END; b.AddStr(prm.name); b.Add(": "); T.Ref(prm.type, b); Ln(b)
				END;
				IF p.ret # NIL THEN b.Add("  result: "); T.Ref(p.ret, b); Ln(b) END;
				FOR j := 0 TO p.locals.Slots() - 1 DO
					IF p.locals.At(j, key, v, x) THEN
						b.Add("  local "); b.Add(key^); b.Add(": "); T.Ref(v(C.VarInfo).type, b); Ln(b)
					END
				END;
				IF p.outer.Count() > 0 THEN
					names := C.SortedKeys(p.outer); b.Add("  outer: ");
					FOR j := 0 TO names.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(names.Get(j)) END;
					Ln(b)
				END;
				FOR j := 0 TO p.contract.requires.len - 1 DO b.Add("  requires: "); Src(p.contract.requires.Get(j)(A.Expr), b); Ln(b) END;
				FOR j := 0 TO p.contract.ensures.len - 1 DO b.Add("  ensures: "); Src(p.contract.ensures.Get(j)(A.Expr), b); Ln(b) END;
				FOR j := 0 TO p.contract.summaryEnsures.len - 1 DO
					b.Add("  summary: "); Src(p.contract.summaryEnsures.Get(j)(A.Expr), b); Ln(b)
				END;
				IF p.contract.helperEquivalence # NIL THEN
					b.Add("  helper equivalence: "); Src(p.contract.helperEquivalence, b); Ln(b)
				END;
				IF ~p.isImported THEN
					names := C.SortedKeys(p.modified); b.Add("  modifies: ");
					FOR j := 0 TO names.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(names.Get(j)) END;
					Ln(b);
					IF p.writesMemory OR p.writesHeap THEN
						b.Add("  writes:"); IF p.writesMemory THEN b.Add(" memory") END; IF p.writesHeap THEN b.Add(" heap") END; Ln(b)
					END;
					Roles(p.body, "  ", b)
				END
			END
		END;
		FOR i := 0 TO info.specFunctions.Slots() - 1 DO
			IF info.specFunctions.At(i, key, v, x) THEN
				fn := v(C.SpecFunction);
				b.Add("spec function "); b.Add(key^); b.Char(" "); b.AddStr(fn.kind);
				IF fn.explicit THEN b.Add(" explicit") END;
				Sig(fn.params, fn.ret, b); Ln(b);
				IF fn.body # NIL THEN b.Add("  body: "); Src(fn.body, b); Ln(b) END;
				IF (fn.derivedText # NIL) & (fn.derivedText^ # "") THEN b.Add("  derived: "); b.AddStr(fn.derivedText); Ln(b) END;
				IF fn.measure # NIL THEN
					b.Add("  measure: "); Src(fn.measure, b); IF fn.recursive THEN b.Add(" [recursive]") END; Ln(b)
				END
			END
		END;
		IF info.lemmas # NIL THEN
			FOR i := 0 TO info.lemmas.len - 1 DO
				lm := info.lemmas.Get(i)(ObvSema.Lemma);
				b.Add("lemma "); b.AddStr(lm.name); Sig(lm.params, T.boolT, b); Ln(b);
				b.Add("  formula: "); Src(lm.body, b); Ln(b);
				IF lm.script # NIL THEN b.Add("  lean: "); b.AddStr(lm.script); Ln(b) END
			END
		END;
		FOR i := 0 TO info.typeInvariants.len - 1 DO
			inv := info.typeInvariants.Get(i)(ObvSema.InvariantInfo);
			b.Add("type invariant "); b.AddStr(inv.record.name); b.Add(": "); b.AddStr(inv.procName); b.Char("(");
			b.AddStr(inv.paramName); b.Char(")"); Ln(b);
			FOR j := 0 TO inv.predicates.len - 1 DO b.Add("  pred: "); Src(inv.predicates.Get(j)(A.Expr), b); Ln(b) END
		END;
		FOR i := 0 TO info.moduleInvariants.len - 1 DO
			b.Add("module invariant: "); Src(info.moduleInvariants.Get(i)(A.Expr), b); Ln(b)
		END;
		FOR i := 0 TO info.globalInvariants.len - 1 DO
			b.Add("global invariant: "); Src(info.globalInvariants.Get(i)(A.Expr), b); Ln(b)
		END;
		FOR i := 0 TO info.objectInvariants.len - 1 DO
			oi := info.objectInvariants.Get(i)(ObvSema.ObjectInvariant);
			IF oi.packed THEN b.Add("packed ") END;
			b.Add("object invariant "); b.AddStr(oi.typeName); b.Char(" "); Pos(oi.line, oi.col, b);
			IF oi.clientAllocatable THEN b.Add(" [allocatable]") END;
			b.Add(": "); Src(oi.expr, b); Ln(b)
		END;
		FOR i := 0 TO info.ghostOwners.len - 1 DO
			g := info.ghostOwners.Get(i)(ObvSema.GhostOwner);
			b.Add("ghost field "); b.AddStr(g.typeName); b.Char("."); b.AddStr(g.field); b.Add(": "); b.AddStr(g.ownerName);
			b.Add(" links: ");
			FOR j := 0 TO g.links.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(g.links.Get(j)) END;
			b.Add(" roots: ");
			FOR j := 0 TO g.roots.len - 1 DO IF j > 0 THEN b.Add(", ") END; b.AddStr(g.roots.Get(j)) END;
			Ln(b)
		END
	END Dump;

END ObvSemDump.
