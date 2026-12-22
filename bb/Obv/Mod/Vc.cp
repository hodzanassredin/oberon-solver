MODULE ObvVc;
(** Генерация условий верификации (verifier.py, ProcedureVerifier и
	verify_module), подмножество M4: целые (с --check-overflow), логические,
	CHAR, массивы (в т.ч. открытые), записи и расширения (варианты VAR-
	параметров), процедуры и вызовы с контрактами, функции в выражениях,
	IF/CASE/WHILE/REPEAT/FOR с инвариантами и decreases, кванторы,
	инварианты типов, модуля и глобальные, усиление инварианта расширения.
	Термы — строки, как в Python; имена констант — ObvSmt.SmtBuilder.

	M5, этап 1 (ADR 0005): массивы записей (ArrVal.cols), IS и охраны записей.
	M5, этап 2 (ADR 0006): спецификационные функции и помощники (define-fun-rec,
	helper_equivalence, ApplyHelperDependencies).
	Нет пока (см. unsupported): указатели и куча, процедурные переменные,
	SYSTEM, SET и REAL, строки, импорт, --pure, --safety. Встретив такое,
	генератор запоминает причину (Unsupported) и прекращает работу.
	Семантические ошибки — ObvTypes.Fail (первая), как SemanticError. *)

	IMPORT ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore, Sm := ObvSema,
		ObvScopes, ObvRoles, ObvHelpers, S := ObvSmt;

	CONST
		intMin = -2147483648; intMax = 2147483647;
		compactChars = 600;
		memoryVar = "$memory";

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Names = A.Names;
		Builder = ObvStr.Builder;

		Value* = POINTER TO ABSTRACT RECORD type-: T.Type END;
		Scalar* = POINTER TO RECORD (Value) term-: Str END;
		ArrVal* = POINTER TO RECORD (Value)
			term-, length-: Str;
			cols-: Map	(** # NIL: RecArrayVal, массив записей по столбцам (поле -> ArrVal) *)
		END;
		RecVal* = POINTER TO RECORD (Value) fields-: Map; inexact: BOOLEAN END;
		MemVal = POINTER TO RECORD (Value) term: Str END;

		Frozen = POINTER TO RECORD (A.Expr) value: Value END;	(* FrozenExpr *)

		State = POINTER TO RECORD env: Map; asm: Names END;

		Obligation* = POINTER TO RECORD
			label-, proc-, goal-: Str;
			line-, col-: INTEGER;
			asm-: Names;
			status-: INTEGER	(** ObvSmt.proved/failed/unknown после решателя *)
		END;

		Report* = POINTER TO RECORD
			name-: Str;
			moduleBody-: BOOLEAN;
			obligations-: A.List;	(** of Obligation *)
			builder-: S.SmtBuilder;
			procName-: Str;	(** proc.name (без варианта) *)
			helpersUsed-: Map	(** helpers_used *)
		END;

		Result* = POINTER TO RECORD
			reports-: A.List;	(** of Report *)
			err-: ObvErrors.Error;	(** семантическая ошибка (SemanticError) *)
			unsupported-: Str	(** вне подмножества M4 *)
		END;

		Verifier = POINTER TO RECORD
			m: Sm.ModuleInfo;
			p: C.ProcInfo;
			b: S.SmtBuilder;
			factNames, factTerms: Names;
			obligations: A.List;
			oldEnv: Map;
			qCounter, forCounter: INTEGER;
			overflow: BOOLEAN;
			dyn: Map;	(* имя параметра -> T.Record *)
			helpersUsed: Map;	(* множество имён помощников *)
			specStack: Names	(* _spec_call_stack *)
		END;

		Ctx = POINTER TO RECORD
			emit, spec, inOld, allowSpec: BOOLEAN;
			old: Map;
			res: Value;
			consts: Map
		END;

		MVis = POINTER TO RECORD (ObvScopes.Visitor) v: Verifier; out: Map END;

	VAR
		unsupported: Str;

	PROCEDURE (o: Obligation) SetStatus* (st: INTEGER), NEW;
	BEGIN
		o.status := st
	END SetStatus;

	(* --- общее ---------------------------------------------------------- *)

	PROCEDURE Ok (): BOOLEAN;
	BEGIN
		RETURN T.Ok() & (unsupported = NIL)
	END Ok;

	PROCEDURE Fail (IN msg: ARRAY OF CHAR; line, col: INTEGER);
	BEGIN
		T.FailS(msg, line, col)
	END Fail;

	PROCEDURE Unsup (IN what: ARRAY OF CHAR; line: INTEGER);
		VAR b: Builder;
	BEGIN
		IF unsupported = NIL THEN
			b := ObvStr.NewBuilder(); b.Add(what);
			IF line > 0 THEN b.Add(" (line "); b.Int(line); b.Char(")") END;
			unsupported := b.Done()
		END
	END Unsup;

	PROCEDURE New (IN s: ARRAY OF CHAR): Str;
	BEGIN
		RETURN ObvStr.New(s)
	END New;

	PROCEDURE Cat (IN a, b, c, d, e: ARRAY OF CHAR): Str;
		VAR x: Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Add(b); x.Add(c); x.Add(d); x.Add(e);
		RETURN x.Done()
	END Cat;

	PROCEDURE IntStr (x: LONGINT): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Int(x);
		RETURN b.Done()
	END IntStr;

	PROCEDURE CopyNames (n: Names): Names;
		VAR r: Names; i: INTEGER;
	BEGIN
		r := A.NewNames(); FOR i := 0 TO n.len - 1 DO r.Add(n.Get(i)) END;
		RETURN r
	END CopyNames;

	PROCEDURE AddAll (dst, src: Names);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO src.len - 1 DO dst.Add(src.Get(i)) END
	END AddAll;

	PROCEDURE NewScalar (term: Str; t: T.Type): Scalar;
		VAR v: Scalar;
	BEGIN
		NEW(v); v.term := term; v.type := t;
		RETURN v
	END NewScalar;

	PROCEDURE NewArr (term, length: Str; t: T.Type): ArrVal;
		VAR v: ArrVal;
	BEGIN
		NEW(v); v.term := term; v.length := length; v.type := t;
		RETURN v
	END NewArr;

	PROCEDURE NewRecArr (cols: Map; length: Str; t: T.Type): ArrVal;
		VAR v: ArrVal;
	BEGIN
		NEW(v); v.term := ObvStr.New("false"); v.cols := cols; v.length := length; v.type := t;
		RETURN v
	END NewRecArr;

	PROCEDURE NewRec (fields: Map; t: T.Type; inexact: BOOLEAN): RecVal;
		VAR v: RecVal;
	BEGIN
		NEW(v); v.fields := fields; v.type := t; v.inexact := inexact;
		RETURN v
	END NewRec;

	PROCEDURE Dummy (): Value;
	BEGIN
		RETURN NewScalar(New("false"), T.boolT)
	END Dummy;

	PROCEDURE NewState (env: Map; asm: Names): State;
		VAR s: State;
	BEGIN
		NEW(s); s.env := env; s.asm := asm;
		RETURN s
	END NewState;

	PROCEDURE Clone (s: State): State;
	BEGIN
		RETURN NewState(ObvScopes.CopyMap(s.env), CopyNames(s.asm))
	END Clone;

	PROCEDURE Get (env: Map; IN name: ARRAY OF CHAR): Value;
		VAR x: ANYPTR;
	BEGIN
		x := env.Get(name);
		IF x = NIL THEN RETURN NIL END;
		RETURN x(Value)
	END Get;

	PROCEDURE TermOf (v: Value): Str;
	BEGIN
		WITH v: Scalar DO RETURN v.term
		| v: ArrVal DO RETURN v.term
		| v: MemVal DO RETURN v.term
		ELSE RETURN New("false")
		END
	END TermOf;

	PROCEDURE Kind (v: Value): INTEGER;
	(* left.type.kind для ScalarVal, иначе -1 *)
	BEGIN
		IF (v # NIL) & (v IS Scalar) & (v.type # NIL) & (v.type IS T.Prim) THEN RETURN v.type.kind END;
		RETURN -1
	END Kind;

	PROCEDURE SortOf (t: T.Type; b: Builder);
	BEGIN
		IF t IS T.Array THEN b.Add("(Array Int "); SortOf(t(T.Array).elem, b); b.Char(")")
		ELSIF T.IsPrimKind(t, T.bool) THEN b.Add("Bool")
		ELSIF T.IsPrimKind(t, T.set) THEN b.Add("(_ BitVec 32)")
		ELSIF T.IsPrimKind(t, T.real) THEN b.Add("Real")
		ELSE b.Add("Int")
		END
	END SortOf;

	PROCEDURE Sort (t: T.Type): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); SortOf(t, b);
		RETURN b.Done()
	END Sort;

	PROCEDURE AllFields (r: T.Record; out: A.List);
	(* all_fields: сначала база *)
	BEGIN
		IF r.base # NIL THEN AllFields(r.base, out) END;
		out.AddAll(r.fields)
	END AllFields;

	PROCEDURE Fields (r: T.Record): A.List;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); AllFields(r, l);
		RETURN l
	END Fields;

	PROCEDURE IsRecordish (t: T.Type): BOOLEAN;
	BEGIN
		WHILE (t # NIL) & (t IS T.Array) DO t := t(T.Array).elem END;
		RETURN (t # NIL) & (t IS T.Record)
	END IsRecordish;

	PROCEDURE InnermostRecord (t: T.Type): T.Record;
	BEGIN
		WHILE t IS T.Array DO t := t(T.Array).elem END;
		RETURN t(T.Record)
	END InnermostRecord;

	PROCEDURE ReplaceInnermost (t, ft: T.Type): T.Type;
	(* typesys.replace_innermost *)
	BEGIN
		IF t IS T.Array THEN
			RETURN T.NewArray(t(T.Array).open, t(T.Array).length, ReplaceInnermost(t(T.Array).elem, ft))
		END;
		RETURN ft
	END ReplaceInnermost;

	PROCEDURE EntryPoint (p: C.ProcInfo): BOOLEAN;
	BEGIN
		RETURN (p.exported OR p.escapes) & ~p.isImported & ~p.isModuleBody
	END EntryPoint;

	PROCEDURE IsParam (p: C.ProcInfo; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO p.params.len - 1 DO
			IF p.params.Get(i)(T.Param).name^ = name THEN RETURN TRUE END
		END;
		RETURN FALSE
	END IsParam;

	PROCEDURE RangeTerm (t: Str; lo, hi: LONGINT): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(and (<= "); b.AddStr(S.Int(lo)); b.Char(" "); b.AddStr(t); b.Add(") (<= "); b.AddStr(t); b.Char(" ");
		b.AddStr(S.Int(hi)); b.Add("))");
		RETURN b.Done()
	END RangeTerm;

	PROCEDURE IntRange (t: Str): Str;
	BEGIN
		RETURN RangeTerm(t, intMin, intMax)
	END IntRange;

	PROCEDURE CharRange (t: Str): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		b.Add("(and (<= 0 "); b.AddStr(t); b.Add(") (<= "); b.AddStr(t); b.Char(" "); b.Int(T.charMax); b.Add("))");
		RETURN b.Done()
	END CharRange;

	(* --- факты типов и обязательства ----------------------------------- *)

	PROCEDURE (v: Verifier) ScalarRange (term: Str; t: T.Type): Str, NEW;
	BEGIN
		IF T.IsPrimKind(t, T.char) THEN RETURN CharRange(term) END;
		IF T.IsPrimKind(t, T.int) & v.overflow THEN RETURN IntRange(term) END;
		RETURN NIL
	END ScalarRange;

	PROCEDURE (v: Verifier) AddFact (name, fact: Str), NEW;
	BEGIN
		v.factNames.Add(name); v.factTerms.Add(fact)
	END AddFact;

	PROCEDURE IsNameStart (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z") OR (ch = "_") OR (ch = "$")
	END IsNameStart;

	PROCEDURE IsNameCh (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsNameStart(ch) OR (ch >= "0") & (ch <= "9") OR (ch = ".")
	END IsNameCh;

	PROCEDURE Tokens (text: Str; out: Names);
	(* _NAME_RE.findall, различные по первому вхождению *)
		VAR i, j: INTEGER; seen: Map; t: Str;
	BEGIN
		seen := ObvMap.New(); i := 0;
		WHILE text[i] # 0X DO
			IF IsNameStart(text[i]) THEN
				j := i; WHILE IsNameCh(text[j]) DO INC(j) END;
				t := ObvStr.Sub(text^, i, j - i);
				IF ~seen.Has(t^) THEN seen.Put(t^, NIL); out.Add(t) END;
				i := j
			ELSE INC(i)
			END
		END
	END Tokens;

	PROCEDURE (v: Verifier) FactsOf (IN name: ARRAY OF CHAR; out: Names), NEW;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO v.factNames.len - 1 DO
			IF v.factNames.Get(i)^ = name THEN out.Add(v.factTerms.Get(i)) END
		END
	END FactsOf;

	PROCEDURE (v: Verifier) RelevantFacts (asm: Names; goal: Str): Names, NEW;
		VAR names, found: Map; facts, toks: Names; i, j: INTEGER; t: Str;
	BEGIN
		facts := A.NewNames();
		IF v.factNames.len = 0 THEN RETURN facts END;
		names := ObvMap.New();
		FOR i := 0 TO v.factNames.len - 1 DO names.Put(v.factNames.Get(i)^, NIL) END;
		found := ObvMap.New();
		FOR i := 0 TO asm.len - 1 DO
			toks := A.NewNames(); Tokens(asm.Get(i), toks);
			FOR j := 0 TO toks.len - 1 DO
				t := toks.Get(j);
				IF names.Has(t^) & ~found.Has(t^) THEN found.Put(t^, NIL); v.FactsOf(t^, facts) END
			END
		END;
		toks := A.NewNames(); Tokens(goal, toks);
		FOR j := 0 TO toks.len - 1 DO
			t := toks.Get(j);
			IF names.Has(t^) & ~found.Has(t^) THEN v.FactsOf(t^, facts) END
		END;
		RETURN facts
	END RelevantFacts;

	PROCEDURE (v: Verifier) AddObligation (line, col: INTEGER; asm: Names; goal, label: Str), NEW;
		VAR o: Obligation;
	BEGIN
		IF ~Ok() OR (goal^ = "true") THEN RETURN END;
		NEW(o); o.label := label; o.proc := v.p.name; o.goal := goal; o.line := line; o.col := col;
		o.asm := v.RelevantFacts(asm, goal); AddAll(o.asm, asm);
		v.obligations.Add(o)
	END AddObligation;

	PROCEDURE (v: Verifier) AddScalarFact (name: Str; t: T.Type), NEW;
		VAR f: Str;
	BEGIN
		f := v.ScalarRange(name, t);
		IF f # NIL THEN v.AddFact(name, f) END
	END AddScalarFact;

	(* --- значения -------------------------------------------------------- *)

	PROCEDURE^ (v: Verifier) InvariantFor (t: T.Type): Sm.InvariantInfo, NEW;

	PROCEDURE (v: Verifier) RejectInvariantElements (a: T.Array), NEW;
		VAR t: T.Type; cur: T.Record; fl: A.List; i: INTEGER; f: T.Field; b: Builder;
	BEGIN
		t := a; WHILE t IS T.Array DO t := t(T.Array).elem END;
		cur := t(T.Record);
		WHILE cur # NIL DO
			IF v.InvariantFor(cur) # NIL THEN
				b := ObvStr.NewBuilder(); b.Add("arrays of records with a type invariant ("); b.AddStr(cur.name);
				b.Add(") are not supported"); T.FailB(b, 0, 0); RETURN
			END;
			cur := cur.base
		END;
		fl := Fields(t(T.Record));
		FOR i := 0 TO fl.len - 1 DO
			f := fl.Get(i)(T.Field);
			IF (f.type IS T.Record) & (v.InvariantFor(f.type) # NIL) THEN
				b := ObvStr.NewBuilder(); b.Add("arrays of records with a type invariant ("); b.AddStr(f.type(T.Record).name);
				b.Add(") are not supported"); T.FailB(b, 0, 0); RETURN
			END;
			IF (f.type IS T.Array) & IsRecordish(f.type) THEN v.RejectInvariantElements(f.type(T.Array)) END
		END
	END RejectInvariantElements;

	PROCEDURE (v: Verifier) Fresh (t: T.Type; IN hint: ARRAY OF CHAR; asm: Names; lenOv: Str): Value, NEW;
		VAR name, len: Str; a: T.Array; fl: A.List; i: INTEGER; f: T.Field; fields: Map; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		IF t IS T.Prim THEN
			name := v.b.Declare(hint, Sort(t)^); v.AddScalarFact(name, t);
			RETURN NewScalar(name, t)
		ELSIF (t IS T.Pointer) OR (t IS T.Proc) THEN
			Unsup("pointer or procedure value", 0); RETURN Dummy()
		ELSIF t IS T.Unsupported THEN
			name := v.b.Declare(hint, "Int");
			RETURN NewScalar(name, t)
		ELSIF t IS T.Array THEN
			a := t(T.Array);
			IF IsRecordish(a) & ~a.open & (lenOv = NIL) THEN lenOv := S.Int(a.length) END;
			IF IsRecordish(a) & (lenOv # NIL) THEN
				v.RejectInvariantElements(a);
				fl := Fields(InnermostRecord(a)); fields := ObvMap.New();
				FOR i := 0 TO fl.len - 1 DO
					f := fl.Get(i)(T.Field);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.Fresh(ReplaceInnermost(a, f.type), b.Done()^, asm, lenOv))
				END;
				RETURN NewRecArr(fields, lenOv, a)
			END;
			IF lenOv # NIL THEN len := lenOv
			ELSIF ~a.open THEN len := S.Int(a.length)
			ELSE
				b := ObvStr.NewBuilder(); b.Add(hint); b.Add("_len");
				len := v.b.Declare(b.Done()^, "Int");
				IF asm # NIL THEN
					asm.Add(Cat("(>= ", len^, " 0)", "", ""));
					IF v.overflow THEN asm.Add(Cat("(<= ", len^, " ", IntStr(intMax)^, ")")) END
				END
			END;
			IF IsRecordish(a) THEN RETURN v.Fresh(a, hint, asm, len) END;
			name := v.b.Declare(hint, Sort(a)^);
			RETURN NewArr(name, len, a)
		ELSIF t IS T.Record THEN
			fl := Fields(t(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
				fields.Put(f.name^, v.Fresh(f.type, b.Done()^, asm, NIL))
			END;
			RETURN NewRec(fields, t, FALSE)
		END;
		Unsup("unsupported type", 0);
		RETURN Dummy()
	END Fresh;

	PROCEDURE (v: Verifier) Havoc (val: Value; IN hint: ARRAY OF CHAR): Value, NEW;
		VAR name: Str; fl: A.List; i: INTEGER; f: T.Field; fields: Map; b: Builder;
	BEGIN
		WITH val: Scalar DO
			name := v.b.Declare(hint, Sort(val.type)^);
			IF (val.type IS T.Pointer) OR (val.type IS T.Proc) THEN v.AddFact(name, Cat("(>= ", name^, " 0)", "", ""))
			ELSE v.AddScalarFact(name, val.type)
			END;
			RETURN NewScalar(name, val.type)
		| val: MemVal DO
			NEW(val); val.term := v.b.Declare(hint, "(Array Int Int)"); RETURN val
		| val: ArrVal DO
			IF val.cols # NIL THEN
				fl := Fields(InnermostRecord(val.type)); fields := ObvMap.New();
				FOR i := 0 TO fl.len - 1 DO
					f := fl.Get(i)(T.Field);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
					fields.Put(f.name^, v.Havoc(Get(val.cols, f.name^), b.Done()^))
				END;
				RETURN NewRecArr(fields, val.length, val.type)
			END;
			name := v.b.Declare(hint, Sort(val.type)^);
			RETURN NewArr(name, val.length, val.type)
		| val: RecVal DO
			fl := Fields(val.type(T.Record)); fields := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(f.name);
				fields.Put(f.name^, v.Havoc(Get(val.fields, f.name^), b.Done()^))
			END;
			RETURN NewRec(fields, val.type, val.inexact)
		ELSE
			Unsup("havoc of this value", 0); RETURN Dummy()
		END
	END Havoc;

	PROCEDURE (v: Verifier) Project (arr: ArrVal; idx: Str; asm: Names; spec: BOOLEAN): Value, NEW;
		VAR term, f: Str; elem: T.Type; fl: A.List; i: INTEGER; fd: T.Field; cols: Map;
	BEGIN
		IF arr.cols # NIL THEN
			elem := arr.type(T.Array).elem;
			fl := Fields(InnermostRecord(arr.type)); cols := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				fd := fl.Get(i)(T.Field);
				cols.Put(fd.name^, v.Project(Get(arr.cols, fd.name^)(ArrVal), idx, asm, spec))
			END;
			IF elem IS T.Record THEN RETURN NewRec(cols, elem, FALSE) END;
			RETURN NewRecArr(cols, S.Int(elem(T.Array).length), elem)
		END;
		term := Cat("(select ", arr.term^, " ", idx^, ")");
		elem := arr.type(T.Array).elem;
		IF elem IS T.Array THEN RETURN NewArr(term, S.Int(elem(T.Array).length), elem) END;
		IF ~spec & ~(elem IS T.Unsupported) THEN
			IF elem IS T.Pointer THEN Unsup("pointer element", 0)
			ELSE f := v.ScalarRange(term, elem); IF f # NIL THEN asm.Add(f) END
			END
		END;
		RETURN NewScalar(term, elem)
	END Project;

	PROCEDURE Update (arr: ArrVal; idx: Str; val: Value): Value;
		VAR nt, sel: Str; b: Builder; fl: A.List; i: INTEGER; fd: T.Field; cols, src: Map;
	BEGIN
		IF arr.cols # NIL THEN
			IF val IS RecVal THEN src := val(RecVal).fields
			ELSIF (val IS ArrVal) & (val(ArrVal).cols # NIL) THEN src := val(ArrVal).cols
			ELSE Fail("internal: record element expected", 0, 0); RETURN arr
			END;
			fl := Fields(InnermostRecord(arr.type)); cols := ObvMap.New();
			FOR i := 0 TO fl.len - 1 DO
				fd := fl.Get(i)(T.Field);
				cols.Put(fd.name^, Update(Get(arr.cols, fd.name^)(ArrVal), idx, Get(src, fd.name^)))
			END;
			RETURN NewRecArr(cols, arr.length, arr.type)
		END;
		nt := TermOf(val);
		sel := Cat("(select ", arr.term^, " ", idx^, ")");
		IF nt^ = sel^ THEN RETURN arr END;
		b := ObvStr.NewBuilder(); b.Add("(store "); b.AddStr(arr.term); b.Char(" "); b.AddStr(idx); b.Char(" ");
		b.AddStr(nt); b.Char(")");
		RETURN NewArr(b.Done(), arr.length, arr.type)
	END Update;

	PROCEDURE (v: Verifier) SharedNames (p: C.ProcInfo): Names, NEW;
		VAR n: Names;
	BEGIN
		n := C.Keys(v.m.globals); AddAll(n, C.Keys(v.m.importedVars)); AddAll(n, C.Keys(p.outer));
		n.Add(New(memoryVar));
		RETURN n
	END SharedNames;

	PROCEDURE (v: Verifier) GlobalsWithMemory (env: Map): Map, NEW;
		VAR n: Names; i: INTEGER; out: Map; x: ANYPTR;
	BEGIN
		n := v.SharedNames(v.p); out := ObvMap.New();
		FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN out.Put(n.Get(i)^, x) END END;
		RETURN out
	END GlobalsWithMemory;

	PROCEDURE (v: Verifier) ContractEnv (env: Map): Map, NEW;
		VAR out: Map; i: INTEGER; prm: T.Param; x: ANYPTR;
	BEGIN
		out := v.GlobalsWithMemory(env);
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := env.Get(prm.name^);
			IF x # NIL THEN out.Put(prm.name^, x) END
		END;
		RETURN out
	END ContractEnv;

	(* --- выражения -------------------------------------------------------- *)

	PROCEDURE CopyCx (c: Ctx): Ctx;
		VAR r: Ctx;
	BEGIN
		NEW(r); r^ := c^;
		RETURN r
	END CopyCx;

	PROCEDURE Cx (emit: BOOLEAN): Ctx;
		VAR c: Ctx;
	BEGIN
		NEW(c); c.emit := emit; c.spec := FALSE; c.inOld := FALSE; c.allowSpec := FALSE; c.old := NIL; c.res := NIL; c.consts := NIL;
		RETURN c
	END Cx;

	PROCEDURE SpecCx (old: Map; res: Value; consts: Map): Ctx;
		VAR c: Ctx;
	BEGIN
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.old := old; c.res := res; c.consts := consts;
		RETURN c
	END SpecCx;

	PROCEDURE^ (v: Verifier) Eval (e: A.Expr; env: Map; asm: Names; c: Ctx): Value, NEW;
	PROCEDURE^ (v: Verifier) AssertInvariantsOfValue (val: Value; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
	PROCEDURE^ (v: Verifier) AssumeInvariantsOfValue (val: Value; env: Map; asm: Names), NEW;
	PROCEDURE^ (v: Verifier) CheckGlobalInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	PROCEDURE^ (v: Verifier) ExecBlock (stmts: A.List; st: State): A.List, NEW;

	PROCEDURE RequireBool (val: Value; e: A.Expr): Str;
	BEGIN
		IF ~Ok() THEN RETURN New("false") END;
		IF Kind(val) # T.bool THEN Fail("must be BOOLEAN", e.line, e.col); RETURN New("false") END;
		RETURN val(Scalar).term
	END RequireBool;

	PROCEDURE RequireInt (val: Value; e: A.Expr): Str;
	BEGIN
		IF ~Ok() THEN RETURN New("0") END;
		IF Kind(val) # T.int THEN Fail("must be INTEGER", e.line, e.col); RETURN New("0") END;
		RETURN val(Scalar).term
	END RequireInt;

	PROCEDURE ValueMatches (expected: T.Type; val: Value): BOOLEAN;
		VAR ea: T.Array; va: T.Array;
	BEGIN
		IF val = NIL THEN RETURN FALSE END;
		IF (expected IS T.Proc) OR (expected IS T.Pointer) THEN RETURN FALSE
		ELSIF expected IS T.Prim THEN
			RETURN (val IS Scalar) & ~(val.type IS T.Pointer) & (val.type.kind = expected.kind)
		ELSIF expected IS T.Array THEN
			IF ~(val IS ArrVal) THEN RETURN FALSE END;
			ea := expected(T.Array); va := val.type(T.Array);
			IF ~T.ElemCompatible(ea.elem, va.elem) THEN RETURN FALSE END;
			IF ea.open THEN RETURN TRUE END;
			RETURN ~va.open & (va.length = ea.length)
		ELSIF expected IS T.Record THEN
			RETURN (val IS RecVal) & (val.type = expected)
		END;
		RETURN FALSE
	END ValueMatches;

	PROCEDURE RequireValue (expected: T.Type; val: Value; e: A.Expr);
	BEGIN
		IF Ok() & ~ValueMatches(expected, val) THEN Fail("value of an unexpected type", e.line, e.col) END
	END RequireValue;

	PROCEDURE (v: Verifier) AddOverflow (term: Str; line, col: INTEGER; asm: Names), NEW;
		VAR x: LONGINT;
	BEGIN
		IF S.LiteralInt(term, x) & (x >= intMin) & (x <= intMax) THEN RETURN END;
		v.AddObligation(line, col, asm, IntRange(term), New("integer overflow"))
	END AddOverflow;

	PROCEDURE (v: Verifier) AddBounds (arr: ArrVal; idx: Str; line, col: INTEGER; asm: Names), NEW;
		VAR i, n: LONGINT;
	BEGIN
		IF S.LiteralInt(idx, i) & S.LiteralInt(arr.length, n) & (0 <= i) & (i < n) THEN RETURN END;
		v.AddObligation(line, col, asm, Cat("(and (>= ", idx^, " 0) (< ", idx^, Cat(" ", arr.length^, "))", "", "")^),
			New("array bounds"))
	END AddBounds;

	PROCEDURE (v: Verifier) ValueEquality (a, b: Value; e: A.Expr): Str, NEW;
		VAR n: Names; fl: A.List; i: INTEGER; f: T.Field;
	BEGIN
		IF ~Ok() THEN RETURN New("false") END;
		IF (a IS Scalar) & (b IS Scalar) THEN
			IF (a.type IS T.Pointer) OR (b.type IS T.Pointer) OR (a.type IS T.Proc) OR (b.type IS T.Proc) THEN
				Unsup("pointer comparison", e.line); RETURN New("false")
			END;
			IF a.type.kind # b.type.kind THEN Fail("cannot compare", e.line, e.col); RETURN New("false") END;
			RETURN S.App("=", a(Scalar).term, b(Scalar).term)
		ELSIF (a IS ArrVal) & (b IS ArrVal) & (a(ArrVal).cols # NIL) & (b(ArrVal).cols # NIL) THEN
			n := A.NewNames(); n.Add(S.App("=", a(ArrVal).length, b(ArrVal).length));
			fl := Fields(InnermostRecord(a.type));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				n.Add(v.ValueEquality(Get(a(ArrVal).cols, f.name^), Get(b(ArrVal).cols, f.name^), e))
			END;
			RETURN S.And(n)
		ELSIF (a IS ArrVal) & (b IS ArrVal) & (a(ArrVal).cols = NIL) & (b(ArrVal).cols = NIL) THEN
			IF a.type(T.Array).elem.kind # b.type(T.Array).elem.kind THEN
				Fail("cannot compare arrays of different element types", e.line, e.col); RETURN New("false")
			END;
			RETURN S.And2(S.App("=", a(ArrVal).length, b(ArrVal).length), S.App("=", a(ArrVal).term, b(ArrVal).term))
		ELSIF (a IS RecVal) & (b IS RecVal) THEN
			IF a.type # b.type THEN Fail("cannot compare records of different types", e.line, e.col); RETURN New("false") END;
			fl := Fields(a.type(T.Record)); n := A.NewNames();
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				n.Add(v.ValueEquality(Get(a(RecVal).fields, f.name^), Get(b(RecVal).fields, f.name^), e))
			END;
			RETURN S.And(n)
		END;
		Fail("cannot compare values of different types", e.line, e.col);
		RETURN New("false")
	END ValueEquality;

	PROCEDURE Pow2 (k: INTEGER): LONGINT;
		VAR x: LONGINT;
	BEGIN
		x := 1; WHILE k > 0 DO x := x * 2; DEC(k) END;
		RETURN x
	END Pow2;

	PROCEDURE Wrap32 (t: Str): Str;
	BEGIN
		RETURN Cat("(- (mod (+ ", t^, " 2147483648) 4294967296) 2147483648)", "", "")
	END Wrap32;

	PROCEDURE (v: Verifier) Shift (IN name: ARRAY OF CHAR; first: Str; k: INTEGER; line, col: INTEGER; asm: Names;
		emit: BOOLEAN): Str, NEW;
		VAR prod, uns, rot: Str; b: Builder;
	BEGIN
		IF k = 0 THEN RETURN first END;
		IF name = "ASR" THEN RETURN Cat("(div ", first^, " ", IntStr(Pow2(k))^, ")")
		ELSIF name = "LSL" THEN
			prod := Cat("(* ", first^, " ", IntStr(Pow2(k))^, ")");
			IF v.overflow & emit THEN v.AddOverflow(prod, line, col, asm) END;
			RETURN prod
		END;
		uns := Cat("(mod ", first^, " 4294967296)", "", "");
		b := ObvStr.NewBuilder();
		b.Add("(+ (div "); b.AddStr(uns); b.Char(" "); b.Int(Pow2(k)); b.Add(") (* (mod "); b.AddStr(uns); b.Char(" ");
		b.Int(Pow2(k)); b.Add(") "); b.Int(Pow2(32 - k)); b.Add("))");
		rot := b.Done();
		RETURN Wrap32(rot)
	END Shift;

	PROCEDURE (v: Verifier) Builtin (e: A.CallExpr; args: A.List; asm: Names; emit: BOOLEAN): Value, NEW;
		VAR name: Str; arity, k: INTEGER; a0: Value; first, shift, term: Str; x: LONGINT; lit: BOOLEAN; b: Builder;
	BEGIN
		name := e.callee(A.Ident).name;
		IF (name^ = "ABS") OR (name^ = "ODD") OR (name^ = "ORD") OR (name^ = "CHR") OR (name^ = "FLOOR") OR (name^ = "FLT") THEN arity := 1
		ELSE arity := 2
		END;
		IF args.len # arity THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		a0 := args.Get(0)(Value);
		IF (name^ = "FLT") OR (name^ = "FLOOR") OR (Kind(a0) = T.real) OR (Kind(a0) = T.set) THEN
			Unsup("REAL/SET builtin", e.line); RETURN Dummy()
		END;
		IF name^ = "ORD" THEN
			IF Kind(a0) = T.char THEN RETURN NewScalar(a0(Scalar).term, T.intT)
			ELSIF Kind(a0) = T.bool THEN RETURN NewScalar(Cat("(ite ", a0(Scalar).term^, " 1 0)", "", ""), T.intT)
			END;
			Fail("ORD expects a CHAR or BOOLEAN argument", e.line, e.col); RETURN Dummy()
		END;
		first := RequireInt(a0, e.args.Get(0)(A.Expr));
		IF name^ = "CHR" THEN
			IF emit THEN
				IF ~S.LiteralInt(first, x) OR (x < 0) OR (x > T.charMax) THEN
					v.AddObligation(e.line, e.col, asm, CharRange(first), New("CHR range"))
				END
			END;
			RETURN NewScalar(first, T.charT)
		ELSIF name^ = "ODD" THEN RETURN NewScalar(Cat("(= (mod ", first^, " 2) 1)", "", ""), T.boolT)
		ELSIF name^ = "ABS" THEN
			IF v.overflow & emit THEN
				v.AddObligation(e.line, e.col, asm, Cat("(not (= ", first^, " ", S.Int(intMin)^, "))"), New("integer overflow"))
			END;
			RETURN NewScalar(Cat("(ite (< ", first^, " 0) (- ", first^, Cat(") ", first^, ")", "", "")^), T.intT)
		END;
		shift := RequireInt(args.Get(1)(Value), e.args.Get(1)(A.Expr));
		lit := S.LiteralInt(shift, x);
		IF emit & (~lit OR (x < 0) OR (x > 31)) THEN
			v.AddObligation(e.line, e.col, asm, Cat("(and (<= 0 ", shift^, ") (<= ", shift^, " 31))"), New("shift count"))
		END;
		IF lit & (x >= 0) & (x <= 31) THEN RETURN NewScalar(v.Shift(name^, first, SHORT(x), e.line, e.col, asm, emit), T.intT) END;
		term := v.Shift(name^, first, 31, e.line, e.col, asm, emit);
		FOR k := 30 TO 0 BY -1 DO
			b := ObvStr.NewBuilder(); b.Add("(ite (= "); b.AddStr(shift); b.Char(" "); b.Int(k); b.Add(") ");
			b.AddStr(v.Shift(name^, first, k, e.line, e.col, asm, emit)); b.Char(" "); b.AddStr(term); b.Char(")");
			term := b.Done()
		END;
		RETURN NewScalar(term, T.intT)
	END Builtin;

	PROCEDURE FormalAccepts (f: T.Param; val: Value): BOOLEAN;
	BEGIN
		IF (val = NIL) OR (val.type = NIL) THEN RETURN FALSE END;
		IF f.byVar & (f.type IS T.Record) & (val.type IS T.Record) THEN
			RETURN val.type(T.Record).Extends(f.type(T.Record))
		END;
		RETURN T.ParamAccepts(f.type, val.type)
	END FormalAccepts;

	PROCEDURE (v: Verifier) StringConst (e: A.Expr; env: Map): BOOLEAN, NEW;
	(* as_string_literal не None (для M4 — вне подмножества) *)
		VAR x: ANYPTR;
	BEGIN
		IF (e IS A.Ident) & ~env.Has(e(A.Ident).name^) THEN
			x := v.p.consts.Get(e(A.Ident).name^);
			IF (x # NIL) & (x(C.ConstValue).type.kind = T.string) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END StringConst;

	PROCEDURE (v: Verifier) EvalArg (arg: A.Expr; ft: T.Type; env: Map; asm: Names; emit: BOOLEAN; consts: Map): Value, NEW;
		VAR c: Ctx;
	BEGIN
		IF (ft IS T.Array) & (v.StringConst(arg, env) OR (arg IS A.StrLit)) THEN Unsup("string argument", arg.line); RETURN Dummy() END;
		IF ft IS T.Proc THEN Unsup("procedure argument", arg.line); RETURN Dummy() END;
		c := Cx(emit); c.consts := consts;
		RETURN v.Eval(arg, env, asm, c)
	END EvalArg;

	PROCEDURE (v: Verifier) UserCall (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR callee: C.ProcInfo; x: ANYPTR; i: INTEGER; f: T.Param; vals: A.List; val, res: Value; formalEnv: Map;
			req: A.Expr; term: Str; b: Builder; sc: Ctx; p: C.ProcInfo;
	BEGIN
		IF c.spec THEN Fail("user-defined function calls in specifications are not supported", e.line, e.col); RETURN Dummy() END;
		IF ~(e.callee IS A.Ident) THEN Fail("method calls are not supported", e.line, e.col); RETURN Dummy() END;
		x := v.m.procs.Get(e.callee(A.Ident).name^);
		IF x = NIL THEN
			p := Sm.ResolveProcName(v.m, e.callee(A.Ident).name, e.line, e.col);
			Fail("undefined function", e.line, e.col); RETURN Dummy()
		END;
		callee := x(C.ProcInfo);
		IF callee.ret = NIL THEN Fail("procedure does not return a value", e.line, e.col); RETURN Dummy() END;
		IF callee.isImported THEN Unsup("imported function call", e.line); RETURN Dummy() END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN Fail("function has VAR parameters", e.line, e.col); RETURN Dummy() END
		END;
		IF callee.modified.Count() > 0 THEN Fail("function may modify module-level variables", e.line, e.col); RETURN Dummy() END;
		IF callee.writesMemory THEN Fail("function may modify SYSTEM memory", e.line, e.col); RETURN Dummy() END;
		IF e.args.len # callee.params.len THEN Fail("wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		vals := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param);
			val := v.EvalArg(e.args.Get(i)(A.Expr), f.type, env, asm, c.emit, c.consts);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~FormalAccepts(f, val) THEN Fail("argument type", e.args.Get(i)(A.Expr).line, e.args.Get(i)(A.Expr).col); RETURN Dummy() END;
			vals.Add(val)
		END;
		FOR i := 0 TO vals.len - 1 DO v.AssertInvariantsOfValue(vals.Get(i)(Value), env, asm, e.line, e.col, TRUE) END;
		formalEnv := v.GlobalsWithMemory(env);
		FOR i := 0 TO callee.params.len - 1 DO formalEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(req, formalEnv, asm, SpecCx(NIL, NIL, callee.consts)), req);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(e.line, e.col, asm, term, b.Done())
		END;
		v.CheckGlobalInvariant(NewState(env, asm), e.line, e.col, Cat("call of ", callee.name^, "", "", "")^);
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(callee.name); b.Add("_expr_result");
		res := v.Fresh(callee.ret, b.Done()^, NIL, NIL);
		FOR i := 0 TO callee.contract.ensures.len - 1 DO
			req := callee.contract.ensures.Get(i)(A.Expr);
			sc := SpecCx(formalEnv, res, callee.consts);
			asm.Add(RequireBool(v.Eval(req, formalEnv, asm, sc), req))
		END;
		v.AssumeInvariantsOfValue(res, env, asm);
		RETURN res
	END UserCall;

	PROCEDURE (v: Verifier) EvalDerivedLoop (fn: C.SpecFunction; bodyEnv: Map; vals: A.List; e: A.CallExpr): Value, NEW;
	(* eval_derived_loop: вызов помощника с одним WHILE — define-fun-rec h_F_loop *)
		VAR loop: ObvHelpers.DerivedLoop; fname, sym, cond, res, body: Str; fnames, fsorts, updates, scratch, args: Names;
			env: Map; i: INTEGER; prm: T.Param; t: T.Type; b: Builder; c: Ctx; val: Value; nParams: INTEGER;

		PROCEDURE Term (x: A.Expr): Str;
			VAR r: Value;
		BEGIN
			r := v.Eval(x, env, scratch, c);
			IF ~Ok() THEN RETURN New("0") END;
			IF ~(r IS Scalar) THEN Fail("derived definition must be scalar", x.line, x.col); RETURN New("0") END;
			RETURN r(Scalar).term
		END Term;

	BEGIN
		IF (fn.derivedLoop = NIL) OR ~(fn.derivedLoop IS ObvHelpers.DerivedLoop) THEN
			Fail("helper has no definition", e.line, e.col); RETURN Dummy()
		END;
		loop := fn.derivedLoop(ObvHelpers.DerivedLoop);
		fname := Cat("h_", fn.name^, "_loop", "", "");
		c := Cx(FALSE); c.spec := TRUE; c.allowSpec := TRUE; c.consts := v.m.constants;
		IF v.b.Fun(fname^) = NIL THEN
			fnames := A.NewNames(); fsorts := A.NewNames(); env := ObvMap.New();
			FOR i := 0 TO fn.params.len - 1 DO
				prm := fn.params.Get(i)(T.Param);
				IF loop.loopParams.Index(prm.name^) >= 0 THEN
					sym := Cat("h_", fn.name^, "_p_", prm.name^, "");
					fnames.Add(sym); fsorts.Add(Sort(prm.type));
					IF prm.type IS T.Array THEN
						fnames.Add(Cat(sym^, "_len", "", "", "")); fsorts.Add(New("Int"));
						env.Put(prm.name^, NewArr(sym, Cat(sym^, "_len", "", "", ""), prm.type))
					ELSE env.Put(prm.name^, NewScalar(sym, prm.type))
					END
				END
			END;
			nParams := fnames.len;
			FOR i := 0 TO loop.loopVars.len - 1 DO
				t := loop.loopVarTypes.Get(i)(T.Type);
				sym := Cat("h_", fn.name^, "_v_", loop.loopVars.Get(i)^, "");
				fnames.Add(sym); fsorts.Add(Sort(t)); env.Put(loop.loopVars.Get(i)^, NewScalar(sym, t))
			END;
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), New(""));
			scratch := A.NewNames();
			cond := Term(loop.cond);
			updates := A.NewNames();
			FOR i := 0 TO loop.updates.len - 1 DO updates.Add(Term(loop.updates.Get(i)(A.Expr))) END;
			res := Term(loop.result);
			IF ~Ok() THEN RETURN Dummy() END;
			b := ObvStr.NewBuilder(); b.Add("(ite "); b.AddStr(cond); b.Add(" ("); b.AddStr(fname);
			FOR i := 0 TO nParams - 1 DO b.Char(" "); b.AddStr(fnames.Get(i)) END;
			FOR i := 0 TO updates.len - 1 DO b.Char(" "); b.AddStr(updates.Get(i)) END;
			b.Add(") "); b.AddStr(res); b.Char(")");
			body := b.Done();
			v.b.SetFun(fname^, fnames, fsorts, Sort(fn.ret), body)
		END;
		args := A.NewNames();
		FOR i := 0 TO fn.params.len - 1 DO
			prm := fn.params.Get(i)(T.Param);
			IF loop.loopParams.Index(prm.name^) >= 0 THEN
				val := vals.Get(i)(Value);
				IF val IS ArrVal THEN args.Add(val(ArrVal).term); args.Add(val(ArrVal).length)
				ELSE args.Add(TermOf(val))
				END
			END
		END;
		scratch := A.NewNames();
		FOR i := 0 TO loop.init.len - 1 DO
			val := v.Eval(loop.init.Get(i)(A.Expr), bodyEnv, scratch, c);
			IF ~Ok() THEN RETURN Dummy() END;
			args.Add(TermOf(val))
		END;
		b := ObvStr.NewBuilder(); b.Char("("); b.AddStr(fname);
		FOR i := 0 TO args.len - 1 DO b.Char(" "); b.AddStr(args.Get(i)) END;
		b.Char(")");
		RETURN NewScalar(b.Done(), fn.ret)
	END EvalDerivedLoop;

	PROCEDURE (v: Verifier) EvalSpecFunction (e: A.CallExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
	(* eval_spec_function: подстановка тела (явного или выведенного) или define-fun-rec *)
		VAR fn: C.SpecFunction; x: ANYPTR; i: INTEGER; prm: T.Param; val, res: Value; vals: A.List; bodyEnv: Map;
			arg: A.Expr; bc: Ctx;
	BEGIN
		x := v.m.specFunctions.Get(e.callee(A.Ident).name^);
		IF x = NIL THEN Fail("undefined specification function", e.line, e.col); RETURN Dummy() END;
		fn := x(C.SpecFunction);
		IF e.args.len # fn.params.len THEN Fail("specification function: wrong number of arguments", e.line, e.col); RETURN Dummy() END;
		IF v.specStack.Index(fn.name^) >= 0 THEN
			Fail("recursive specification function is not supported", e.line, e.col); RETURN Dummy()
		END;
		IF fn.kind^ = "helper" THEN v.helpersUsed.Put(fn.name^, NIL) END;
		vals := A.NewList(); bodyEnv := ObvMap.New();
		FOR i := 0 TO fn.params.len - 1 DO
			prm := fn.params.Get(i)(T.Param); arg := e.args.Get(i)(A.Expr);
			val := v.Eval(arg, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~ValueMatches(prm.type, val) THEN
				Fail("argument of specification function: unexpected type", arg.line, arg.col); RETURN Dummy()
			END;
			vals.Add(val); bodyEnv.Put(prm.name^, val)
		END;
		IF fn.body = NIL THEN RETURN v.EvalDerivedLoop(fn, bodyEnv, vals, e) END;
		v.specStack.Add(fn.name);
		bc := Cx(FALSE); bc.spec := TRUE; bc.allowSpec := TRUE; bc.consts := v.m.constants;
		res := v.Eval(fn.body, bodyEnv, asm, bc);
		v.specStack.Set(v.specStack.len - 1, New(""));	(* pop: имя не совпадёт ни с одной функцией *)
		IF ~Ok() THEN RETURN Dummy() END;
		IF ~ValueMatches(fn.ret, res) THEN Fail("specification function returned an unexpected type", e.line, e.col); RETURN Dummy() END;
		RETURN res
	END EvalSpecFunction;

	PROCEDURE (v: Verifier) FreshQ (): Str, NEW;
		VAR b: Builder; n: Str;
	BEGIN
		LOOP
			INC(v.qCounter); b := ObvStr.NewBuilder(); b.Add("q_"); b.Int(v.qCounter); n := b.Done();
			IF ~v.b.decls.Has(n^) THEN RETURN n END
		END
	END FreshQ;

	PROCEDURE (v: Verifier) EvalQuant (e: A.QuantExpr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR q: Names; env2, old2: Map; i, j: INTEGER; val: Value; dom, body, term: Str; c2: Ctx; b: Builder;
	BEGIN
		IF e.vars.len = 0 THEN Fail("quantifier bound variables must be distinct and non-empty", e.line, e.col); RETURN Dummy() END;
		FOR i := 0 TO e.vars.len - 1 DO
			FOR j := i + 1 TO e.vars.len - 1 DO
				IF e.vars.Get(i)^ = e.vars.Get(j)^ THEN Fail("quantifier bound variables must be distinct", e.line, e.col); RETURN Dummy() END
			END
		END;
		q := A.NewNames(); FOR i := 0 TO e.vars.len - 1 DO q.Add(v.FreshQ()) END;
		env2 := ObvScopes.CopyMap(env); old2 := NIL; IF c.old # NIL THEN old2 := ObvScopes.CopyMap(c.old) END;
		FOR i := 0 TO e.vars.len - 1 DO
			IF v.m.specFunctions.Has(e.vars.Get(i)^) THEN Fail("quantifier variable collides with a specification function", e.line, e.col); RETURN Dummy() END;
			val := NewScalar(q.Get(i), T.intT);
			env2.Put(e.vars.Get(i)^, val); IF old2 # NIL THEN old2.Put(e.vars.Get(i)^, val) END
		END;
		c2 := CopyCx(c); c2.emit := FALSE; c2.old := old2;
		dom := RequireBool(v.Eval(e.domain, env2, asm, c2), e.domain);
		body := RequireBool(v.Eval(e.body, env2, asm, c2), e.body);
		IF e.kind^ = "forall" THEN term := S.App("=>", dom, body) ELSE term := S.App("and", dom, body) END;
		FOR i := q.len - 1 TO 0 BY -1 DO
			b := ObvStr.NewBuilder(); b.Char("("); b.AddStr(e.kind); b.Add(" (("); b.AddStr(q.Get(i)); b.Add(" Int)) ");
			b.AddStr(term); b.Char(")"); term := b.Done()
		END;
		RETURN NewScalar(term, T.boolT)
	END EvalQuant;

	PROCEDURE (v: Verifier) EvalBinop (e: A.BinOp; l, r: Value; asm: Names; emit: BOOLEAN): Value, NEW;
		VAR op: Str; lk, rk: INTEGER; a, b, term: Str; x: LONGINT; eq: Str; s: Builder;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		op := e.op; lk := Kind(l); rk := Kind(r);
		IF (lk = T.set) OR (rk = T.set) OR (lk = T.real) OR (rk = T.real) OR (op^ = "IN") THEN
			Unsup("SET/REAL operation", e.line); RETURN Dummy()
		END;
		IF op^ = "/" THEN Fail("'/' is defined for REAL and SET only", e.line, e.col); RETURN Dummy() END;
		IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
			a := RequireInt(l, e.left); b := RequireInt(r, e.right);
			IF ~Ok() THEN RETURN Dummy() END;
			IF (op^ = "DIV") OR (op^ = "MOD") THEN
				IF emit & (~S.LiteralInt(b, x) OR (x <= 0)) THEN
					v.AddObligation(e.line, e.col, asm, Cat("(> ", b^, " 0)", "", ""), New("positive divisor"))
				END;
				IF op^ = "DIV" THEN RETURN NewScalar(S.App("div", a, b), T.intT) END;
				RETURN NewScalar(S.App("mod", a, b), T.intT)
			END;
			term := S.App(op^, a, b);
			IF v.overflow & emit THEN v.AddOverflow(term, e.line, e.col, asm) END;
			RETURN NewScalar(term, T.intT)
		ELSIF (op^ = "&") OR (op^ = "|") OR (op^ = "OR") THEN
			a := RequireBool(l, e.left); b := RequireBool(r, e.right);
			IF op^ = "&" THEN RETURN NewScalar(S.And2(a, b), T.boolT) END;
			RETURN NewScalar(S.Or2(a, b), T.boolT)
		ELSIF op^ = "->" THEN
			a := RequireBool(l, e.left); b := RequireBool(r, e.right);
			RETURN NewScalar(S.Or2(S.Not(a), b), T.boolT)
		ELSIF (op^ = "=") OR (op^ = "#") THEN
			eq := v.ValueEquality(l, r, e);
			IF op^ = "#" THEN eq := S.Not(eq) END;
			RETURN NewScalar(eq, T.boolT)
		ELSIF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
			IF (lk = T.char) & (rk = T.char) THEN RETURN NewScalar(S.App(op^, l(Scalar).term, r(Scalar).term), T.boolT) END;
			a := RequireInt(l, e.left); b := RequireInt(r, e.right);
			RETURN NewScalar(S.App(op^, a, b), T.boolT)
		END;
		s := ObvStr.NewBuilder(); s.Add("unsupported operator "); s.AddStr(op);
		Unsup(s.Done()^, e.line);
		RETURN Dummy()
	END EvalBinop;

	PROCEDURE^ CollectRecordTypes (m: Sm.ModuleInfo): A.List;
	PROCEDURE^ Contains (l: A.List; x: ANYPTR): BOOLEAN;

	PROCEDURE (v: Verifier) LookupType (IN name: ARRAY OF CHAR): T.Type, NEW;
		VAR x: ANYPTR;
	BEGIN
		x := v.p.types.Get(name); IF x = NIL THEN x := v.m.types.Get(name) END;
		IF x = NIL THEN RETURN NIL END;
		RETURN x(T.Type)
	END LookupType;

	PROCEDURE (v: Verifier) RecordDynType (val: Value; target: T.Type; line, col: INTEGER): T.Record, NEW;
	(* record_dynamic_type *)
		VAR known: A.List; b: Builder;
	BEGIN
		IF ~(val IS RecVal) OR (target = NIL) OR ~(target IS T.Record) THEN
			Fail("a record type test needs a record variable and a record type", line, col); RETURN NIL
		END;
		IF val(RecVal).inexact THEN
			Fail("type tests and guards on a dereferenced record (p^ passed as a VAR parameter) are not supported", line, col);
			RETURN NIL
		END;
		known := CollectRecordTypes(v.m);
		IF ~Contains(known, target) OR ~Contains(known, val.type) THEN
			b := ObvStr.NewBuilder(); b.Add("record type test with "); b.AddStr(target(T.Record).name);
			b.Add(": type not in this module's closed world"); T.FailB(b, line, col); RETURN NIL
		END;
		RETURN val.type(T.Record)
	END RecordDynType;

	PROCEDURE (v: Verifier) IsGuardCall (e: A.CallExpr; env: Map): BOOLEAN, NEW;
		VAR root: A.Ident; arg: A.Expr;
	BEGIN
		IF e.args.len # 1 THEN RETURN FALSE END;
		root := Sm.RootIdent(e.callee);
		IF root = NIL THEN RETURN FALSE END;
		IF (e.callee IS A.Ident) & v.m.procs.Has(e.callee(A.Ident).name^) THEN RETURN FALSE END;
		IF ~env.Has(root.name^) THEN RETURN FALSE END;
		arg := e.args.Get(0)(A.Expr);
		RETURN (arg IS A.Ident) & v.p.types.Has(arg(A.Ident).name^) & ~env.Has(arg(A.Ident).name^)
	END IsGuardCall;

	PROCEDURE (v: Verifier) EvalTypeGuard (base: A.Expr; IN tname: ARRAY OF CHAR; line, col: INTEGER; env: Map;
		asm: Names; c: Ctx): Value, NEW;
		VAR target: T.Type; val: Value; dyn: T.Record; b: Builder;
	BEGIN
		target := v.LookupType(tname);
		IF target = NIL THEN Fail("unknown type in type guard", line, col); RETURN Dummy() END;
		val := v.Eval(base, env, asm, c);
		IF ~Ok() THEN RETURN Dummy() END;
		IF (val IS RecVal) OR (target IS T.Record) THEN
			dyn := v.RecordDynType(val, target, line, col);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~dyn.Extends(target(T.Record)) THEN
				IF c.emit THEN v.AddObligation(line, col, asm, New("false"), New("type guard")) END;
				b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_guard");
				RETURN v.Fresh(target, b.Done()^, NIL, NIL)
			END;
			RETURN val
		END;
		Unsup("pointer type guard", line); RETURN Dummy()
	END EvalTypeGuard;

	PROCEDURE (v: Verifier) Eval (e: A.Expr; env: Map; asm: Names; c: Ctx): Value, NEW;
		VAR dyn: T.Record; tt: T.Type; x: ANYPTR; cv: C.ConstValue; val, base, idx: Value; name, term, g: Str; f: T.Field; consts: Map;
			c2: Ctx; sub, extra: Names; start, i: INTEGER; args: A.List; ix: LONGINT; n: LONGINT; s: Builder;
			left, right: Value;
	BEGIN
		IF ~Ok() THEN RETURN Dummy() END;
		IF c.consts = NIL THEN c := CopyCx(c); c.consts := v.p.consts END;
		consts := c.consts;
		WITH e: Frozen DO RETURN e.value
		| e: A.IntLit DO RETURN NewScalar(S.Int(e.value), T.intT)
		| e: A.BoolLit DO RETURN NewScalar(S.Bool(e.value), T.boolT)
		| e: A.CharLit DO RETURN NewScalar(IntStr(e.value), T.charT)
		| e: A.StrLit DO
			IF (ObvStr.Len(e.value^) = 1) & (ORD(e.value[0]) <= T.charMax) THEN RETURN NewScalar(IntStr(ORD(e.value[0])), T.charT) END;
			Unsup("string literal", e.line); RETURN Dummy()
		| e: A.Ident DO
			name := e.name;
			x := env.Get(name^); IF x # NIL THEN RETURN x(Value) END;
			x := consts.Get(name^);
			IF x # NIL THEN
				cv := x(C.ConstValue);
				IF cv.type.kind = T.int THEN RETURN NewScalar(S.Int(cv.int), cv.type)
				ELSIF cv.type.kind = T.char THEN RETURN NewScalar(S.Int(cv.int), cv.type)
				ELSIF cv.type.kind = T.bool THEN RETURN NewScalar(S.Bool(cv.int # 0), cv.type)
				END;
				Unsup("string/SET/REAL constant", e.line); RETURN Dummy()
			END;
			IF v.m.procs.Has(name^) & ~v.m.specFunctions.Has(name^) THEN Unsup("procedure value", e.line); RETURN Dummy() END;
			x := v.m.globals.Get(name^);
			IF (x # NIL) & (x(C.VarInfo).type IS T.Unsupported) THEN Fail("module variable has an unsupported type", e.line, e.col); RETURN Dummy() END;
			Fail("undefined variable", e.line, e.col); RETURN Dummy()
		| e: A.QuantExpr DO RETURN v.EvalQuant(e, env, asm, c)
		| e: A.ResultExpr DO
			IF (c.res = NIL) & env.Has("result") & ~c.inOld THEN RETURN Get(env, "result") END;
			IF c.res = NIL THEN Fail("'result' is only available when checking a function's return", e.line, e.col); RETURN Dummy() END;
			IF c.inOld THEN Fail("'result' cannot appear inside 'old(...)'", e.line, e.col); RETURN Dummy() END;
			RETURN c.res
		| e: A.OldExpr DO
			IF c.old = NIL THEN Fail("'old' is only available in postconditions", e.line, e.col); RETURN Dummy() END;
			c2 := CopyCx(c); c2.emit := FALSE; c2.res := NIL; c2.spec := TRUE; c2.inOld := TRUE;
			RETURN v.Eval(e.inner, c.old, asm, c2)
		| e: A.Field DO
			base := v.Eval(e.base, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF (base IS Scalar) & (base.type IS T.Pointer) THEN Unsup("pointer field", e.line); RETURN Dummy() END;
			IF ~(base IS RecVal) THEN Fail("field selection on a non-record value", e.line, e.col); RETURN Dummy() END;
			f := base.type(T.Record).FieldOf(e.name^);
			IF ~T.Ok() THEN RETURN Dummy() END;
			IF f = NIL THEN Fail("record has no such field", e.line, e.col); RETURN Dummy() END;
			RETURN Get(base(RecVal).fields, e.name^)
		| e: A.Index DO
			base := v.Eval(e.base, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ~(base IS ArrVal) THEN Fail("indexing a non-array value", e.line, e.col); RETURN Dummy() END;
			term := RequireInt(v.Eval(e.index, env, asm, c), e.index);
			IF ~Ok() THEN RETURN Dummy() END;
			IF c.emit THEN v.AddBounds(base(ArrVal), term, e.line, e.col, asm) END;
			RETURN v.Project(base(ArrVal), term, asm, c.spec)
		| e: A.CallExpr DO
			IF (e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident) & (e.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				Unsup("SYSTEM", e.line); RETURN Dummy()
			END;
			IF ((e.callee IS A.Ident) OR (e.callee IS A.Field) OR (e.callee IS A.Index) OR (e.callee IS A.Deref)
				OR (e.callee IS A.TypeGuard)) & v.IsGuardCall(e, env) THEN
				RETURN v.EvalTypeGuard(e.callee, e.args.Get(0)(A.Ident).name^, e.line, e.col, env, asm, c)
			END;
			IF ~(e.callee IS A.Ident) THEN Unsup("call through a designator", e.line); RETURN Dummy() END;
			name := e.callee(A.Ident).name;
			IF ((name^ = "Reach") OR (name^ = "ListLen")) & ~v.m.procs.Has(name^) THEN Unsup("reachability", e.line); RETURN Dummy() END;
			IF name^ = "LEN" THEN
				IF e.args.len # 1 THEN Fail("LEN expects exactly one argument", e.line, e.col); RETURN Dummy() END;
				val := v.Eval(e.args.Get(0)(A.Expr), env, asm, c);
				IF ~Ok() THEN RETURN Dummy() END;
				IF ~(val IS ArrVal) THEN Fail("LEN requires an array argument", e.line, e.col); RETURN Dummy() END;
				RETURN NewScalar(val(ArrVal).length, T.intT)
			END;
			IF C.IsBuiltinFunction(name^, v.m.procs) THEN
				args := A.NewList();
				FOR i := 0 TO e.args.len - 1 DO args.Add(v.Eval(e.args.Get(i)(A.Expr), env, asm, c)) END;
				IF ~Ok() THEN RETURN Dummy() END;
				RETURN v.Builtin(e, args, asm, c.emit)
			END;
			IF v.m.specFunctions.Has(name^) & (c.allowSpec OR v.m.helperProcs.Has(name^)) THEN
				RETURN v.EvalSpecFunction(e, env, asm, c)
			END;
			IF ~c.spec & env.Has(name^) & (Sm.VariableType(v.m, v.p, name) IS T.Proc) THEN
				Unsup("procedure variable call", e.line); RETURN Dummy()
			END;
			RETURN v.UserCall(e, env, asm, c)
		| e: A.UnOp DO
			val := v.Eval(e.operand, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF (e.op^ = "-") & ((Kind(val) = T.set) OR (Kind(val) = T.real)) THEN Unsup("SET/REAL negation", e.line); RETURN Dummy() END;
			IF e.op^ = "-" THEN
				term := Cat("(- ", RequireInt(val, e.operand)^, ")", "", "");
				IF v.overflow & c.emit THEN v.AddOverflow(term, e.line, e.col, asm) END;
				RETURN NewScalar(term, T.intT)
			ELSIF e.op^ = "~" THEN
				RETURN NewScalar(S.Not(RequireBool(val, e.operand)), T.boolT)
			END;
			Fail("unsupported unary operator", e.line, e.col); RETURN Dummy()
		| e: A.BinOp DO
			IF e.op^ = "IS" THEN
				left := v.Eval(e.left, env, asm, c);
				IF ~Ok() THEN RETURN Dummy() END;
				IF ~(e.right IS A.Ident) THEN Fail("IS needs a type name", e.line, e.col); RETURN Dummy() END;
				tt := v.LookupType(e.right(A.Ident).name^);
				IF (left IS RecVal) OR ((tt # NIL) & (tt IS T.Record)) THEN
					dyn := v.RecordDynType(left, tt, e.line, e.col);
					IF ~Ok() THEN RETURN Dummy() END;
					RETURN NewScalar(S.Bool(dyn.Extends(tt(T.Record))), T.boolT)
				END;
				Unsup("pointer IS", e.line); RETURN Dummy()
			END;
			left := v.Eval(e.left, env, asm, c);
			IF ~Ok() THEN RETURN Dummy() END;
			IF ((e.op^ = "&") OR (e.op^ = "OR")) & c.emit & ~c.spec THEN
				term := RequireBool(left, e.left);
				IF e.op^ = "&" THEN g := term ELSE g := S.Not(term) END;
				sub := CopyNames(asm); sub.Add(g); start := sub.len;
				right := v.Eval(e.right, env, sub, c);
				IF sub.len > start THEN
					extra := A.NewNames(); FOR i := start TO sub.len - 1 DO extra.Add(sub.Get(i)) END;
					asm.Add(S.App("=>", g, S.And(extra)))
				END;
				RETURN v.EvalBinop(e, left, right, asm, c.emit)
			END;
			right := v.Eval(e.right, env, asm, c);
			RETURN v.EvalBinop(e, left, right, asm, c.emit)
		| e: A.TypeGuard DO
			RETURN v.EvalTypeGuard(e.base, e.typeName^, e.line, e.col, env, asm, c)
		ELSE
			Unsup("expression", e.line); RETURN Dummy()
		END
	END Eval;

	(* --- инварианты типов, модуля, глобальные ---------------------------- *)

	PROCEDURE (v: Verifier) InvariantFor (t: T.Type): Sm.InvariantInfo, NEW;
		VAR r: T.Record; i: INTEGER; info: Sm.InvariantInfo;
	BEGIN
		IF (t = NIL) OR ~(t IS T.Record) THEN RETURN NIL END;
		r := t(T.Record);
		WHILE r # NIL DO
			FOR i := 0 TO v.m.typeInvariants.len - 1 DO
				info := v.m.typeInvariants.Get(i)(Sm.InvariantInfo);
				IF info.record = r THEN RETURN info END
			END;
			r := r.base
		END;
		RETURN NIL
	END InvariantFor;

	PROCEDURE Contains (l: A.List; x: ANYPTR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF l.Get(i) = x THEN RETURN TRUE END END;
		RETURN FALSE
	END Contains;

	PROCEDURE (v: Verifier) Nodes (val: Value; seen, out: A.List), NEW;
		VAR fl: A.List; i: INTEGER;
	BEGIN
		IF (val # NIL) & (val IS RecVal) THEN
			IF Contains(seen, val) THEN RETURN END;
			seen.Add(val);
			IF v.InvariantFor(val.type) # NIL THEN out.Add(val) END;
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO v.Nodes(Get(val(RecVal).fields, fl.Get(i)(T.Field).name^), seen, out) END
		END
	END Nodes;

	PROCEDURE (v: Verifier) InvariantNodes (val: Value): A.List, NEW;
		VAR out: A.List;
	BEGIN
		out := A.NewList(); v.Nodes(val, A.NewList(), out);
		RETURN out
	END InvariantNodes;

	PROCEDURE (v: Verifier) EvaluateInvariant (info: Sm.InvariantInfo; node: Value; env: Map; asm: Names): Names, NEW;
		VAR ienv: Map; g: Names; i: INTEGER; x: ANYPTR; out: Names; pred: A.Expr;
	BEGIN
		ienv := ObvMap.New(); g := C.Keys(v.m.globals);
		FOR i := 0 TO g.len - 1 DO x := env.Get(g.Get(i)^); IF x # NIL THEN ienv.Put(g.Get(i)^, x) END END;
		ienv.Put(info.paramName^, node);
		out := A.NewNames();
		FOR i := 0 TO info.predicates.len - 1 DO
			pred := info.predicates.Get(i)(A.Expr);
			out.Add(RequireBool(v.Eval(pred, ienv, asm, SpecCx(NIL, NIL, info.proc.consts)), pred))
		END;
		RETURN out
	END EvaluateInvariant;

	PROCEDURE (v: Verifier) AssertInvariantsOfNodes (nodes: A.List; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
		VAR all, terms: Names; i, j: INTEGER; info: Sm.InvariantInfo; node: Value;
	BEGIN
		all := A.NewNames();
		FOR i := 0 TO nodes.len - 1 DO
			node := nodes.Get(i)(Value); info := v.InvariantFor(node.type);
			IF info # NIL THEN
				terms := v.EvaluateInvariant(info, node, env, asm);
				FOR j := 0 TO terms.len - 1 DO
					v.AddObligation(line, col, asm, terms.Get(j), Cat("type invariant ", info.record.name^, "", "", ""))
				END;
				AddAll(all, terms)
			END
		END;
		IF assume THEN AddAll(asm, all) END
	END AssertInvariantsOfNodes;

	PROCEDURE (v: Verifier) AssertInvariantsOfValue (val: Value; env: Map; asm: Names; line, col: INTEGER;
		assume: BOOLEAN), NEW;
	BEGIN
		v.AssertInvariantsOfNodes(v.InvariantNodes(val), env, asm, line, col, assume)
	END AssertInvariantsOfValue;

	PROCEDURE (v: Verifier) AssumeInvariantsOfValue (val: Value; env: Map; asm: Names), NEW;
		VAR nodes: A.List; i: INTEGER; info: Sm.InvariantInfo; node: Value;
	BEGIN
		nodes := v.InvariantNodes(val);
		FOR i := 0 TO nodes.len - 1 DO
			node := nodes.Get(i)(Value); info := v.InvariantFor(node.type);
			IF info # NIL THEN AddAll(asm, v.EvaluateInvariant(info, node, env, asm)) END
		END
	END AssumeInvariantsOfValue;

	PROCEDURE (v: Verifier) InvTerms (invs: A.List; env: Map; asm: Names): Names, NEW;
		VAR ienv: Map; n: Names; i: INTEGER; x: ANYPTR; out: Names; e: A.Expr;
	BEGIN
		n := v.SharedNames(v.p); ienv := ObvMap.New();
		FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN ienv.Put(n.Get(i)^, x) END END;
		out := A.NewNames();
		FOR i := 0 TO invs.len - 1 DO
			e := invs.Get(i)(A.Expr);
			out.Add(RequireBool(v.Eval(e, ienv, asm, SpecCx(NIL, NIL, v.m.constants)), e))
		END;
		RETURN out
	END InvTerms;

	PROCEDURE (v: Verifier) CheckInvs (invs: A.List; st: State; line, col: INTEGER; IN kind, what: ARRAY OF CHAR), NEW;
		VAR terms: Names; i: INTEGER; b: Builder;
	BEGIN
		IF invs.len = 0 THEN RETURN END;
		terms := v.InvTerms(invs, st.env, st.asm);
		FOR i := 0 TO terms.len - 1 DO
			b := ObvStr.NewBuilder(); b.Add(kind); b.Add(" invariant #"); b.Int(i + 1); b.Add(" ("); b.Add(what); b.Char(")");
			v.AddObligation(line, col, st.asm, terms.Get(i), b.Done())
		END
	END CheckInvs;

	PROCEDURE (v: Verifier) CheckGlobalInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	BEGIN
		v.CheckInvs(v.m.globalInvariants, st, line, col, "global", what)
	END CheckGlobalInvariant;

	PROCEDURE (v: Verifier) CheckModuleInvariant (st: State; line, col: INTEGER; IN what: ARRAY OF CHAR), NEW;
	BEGIN
		v.CheckInvs(v.m.moduleInvariants, st, line, col, "module", what)
	END CheckModuleInvariant;

	PROCEDURE (v: Verifier) AssumeGlobalInvariant (st: State), NEW;
	BEGIN
		IF v.m.globalInvariants.len > 0 THEN AddAll(st.asm, v.InvTerms(v.m.globalInvariants, st.env, st.asm)) END
	END AssumeGlobalInvariant;

	PROCEDURE (v: Verifier) AssumeModuleInvariant (st: State), NEW;
	BEGIN
		IF v.m.moduleInvariants.len > 0 THEN AddAll(st.asm, v.InvTerms(v.m.moduleInvariants, st.env, st.asm)) END
	END AssumeModuleInvariant;

	PROCEDURE (v: Verifier) CheckExitInvariants (st: State; res: Value; line, col: INTEGER), NEW;
		VAR g: Names; i: INTEGER; x: ANYPTR; prm: T.Param;
	BEGIN
		g := C.Keys(v.m.globals);
		FOR i := 0 TO g.len - 1 DO
			x := st.env.Get(g.Get(i)^);
			IF x # NIL THEN v.AssertInvariantsOfValue(x(Value), st.env, st.asm, line, col, FALSE) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := st.env.Get(prm.name^);
			IF prm.byVar & (x # NIL) THEN v.AssertInvariantsOfValue(x(Value), st.env, st.asm, line, col, FALSE) END
		END;
		IF res # NIL THEN v.AssertInvariantsOfValue(res, st.env, st.asm, line, col, FALSE) END
	END CheckExitInvariants;

	PROCEDURE (v: Verifier) CheckPostconditions (st: State; res: Value; line, col: INTEGER), NEW;
		VAR what: Str; post: Map; i: INTEGER; ens: A.Expr; term: Str; b: Builder;
	BEGIN
		IF v.p.isModuleBody THEN what := New("module body") ELSE what := Cat("exit of ", v.p.name^, "", "", "") END;
		IF EntryPoint(v.p) OR v.p.isModuleBody THEN v.CheckModuleInvariant(st, line, col, what^) END;
		v.CheckGlobalInvariant(st, line, col, what^);
		post := v.ContractEnv(st.env);
		FOR i := 0 TO v.p.contract.ensures.len - 1 DO
			ens := v.p.contract.ensures.Get(i)(A.Expr);
			term := RequireBool(v.Eval(ens, post, st.asm, SpecCx(v.oldEnv, res, NIL)), ens);
			b := ObvStr.NewBuilder(); b.Add("postcondition #"); b.Int(i + 1);
			v.AddObligation(ens.line, ens.col, st.asm, term, b.Done())
		END;
		IF v.p.contract.helperEquivalence # NIL THEN
			ens := v.p.contract.helperEquivalence;
			term := RequireBool(v.Eval(ens, post, st.asm, SpecCx(v.oldEnv, res, NIL)), ens);
			v.AddObligation(ens.line, ens.col, st.asm, term, New("code agrees with explicit definition"))
		END;
		v.CheckExitInvariants(st, res, line, col)
	END CheckPostconditions;

	(* --- присваивание ----------------------------------------------------- *)

	PROCEDURE^ (v: Verifier) Write (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;

	PROCEDURE (v: Verifier) NameLarge (val: Value; asm: Names; IN hint: ARRAY OF CHAR): Value, NEW;
		VAR fl: A.List; fd: T.Field; name: Str; fields: Map; i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; nv: Value; same: BOOLEAN; b: Builder;
	BEGIN
		WITH val: ArrVal DO
			IF val.cols # NIL THEN
				fields := ObvMap.New(); same := TRUE; fl := Fields(InnermostRecord(val.type));
				FOR i := 0 TO fl.len - 1 DO
					fd := fl.Get(i)(T.Field); x := val.cols.Get(fd.name^);
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(fd.name);
					nv := v.NameLarge(x(Value), asm, b.Done()^);
					IF nv # x THEN same := FALSE END;
					fields.Put(fd.name^, nv)
				END;
				IF same THEN RETURN val END;
				RETURN NewRecArr(fields, val.length, val.type)
			END;
			IF ObvStr.Len(val.term^) <= compactChars THEN RETURN val END;
			name := v.b.Declare(hint, Sort(val.type)^);
			asm.Add(S.App("=", name, val.term));
			RETURN NewArr(name, val.length, val.type)
		| val: RecVal DO
			fields := ObvMap.New(); same := TRUE; fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO	(* порядок объявления полей, как dict в Python (ADR 0006) *)
				fd := fl.Get(i)(T.Field); x := val.fields.Get(fd.name^);
				IF x # NIL THEN
					b := ObvStr.NewBuilder(); b.Add(hint); b.Char("_"); b.AddStr(fd.name);
					nv := v.NameLarge(x(Value), asm, b.Done()^);
					IF nv # x THEN same := FALSE END;
					fields.Put(fd.name^, nv)
				END
			END;
			IF same THEN RETURN val END;
			RETURN NewRec(fields, val.type, val.inexact)
		ELSE RETURN val
		END
	END NameLarge;

	PROCEDURE (v: Verifier) Compact (st: State; target: A.Expr), NEW;
		VAR root: A.Ident; val, nv: Value; b: Builder;
	BEGIN
		root := Sm.RootIdent(target);
		IF (root # NIL) & st.env.Has(root.name^) THEN
			val := Get(st.env, root.name^);
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(root.name); b.Add("_w");
			nv := v.NameLarge(val, st.asm, b.Done()^);
			IF nv # val THEN st.env.Put(root.name^, nv) END
		END
	END Compact;

	PROCEDURE (v: Verifier) WriteGuarded (st: State; target, base: A.Expr; tname: Str; val: Value; allowOpen: BOOLEAN), NEW;
		VAR gt: T.Type; brec: Value; dyn: T.Record;
	BEGIN
		gt := v.LookupType(tname^);
		IF (gt # NIL) & (gt IS T.Record) & (val IS RecVal) THEN
			brec := v.Eval(base, st.env, st.asm, Cx(FALSE));
			IF ~Ok() THEN RETURN END;
			dyn := v.RecordDynType(brec, gt, target.line, target.col);
			IF ~Ok() THEN RETURN END;
			IF ~dyn.Extends(gt(T.Record)) THEN
				v.AddObligation(target.line, target.col, st.asm, New("false"), New("type guard")); RETURN
			END;
			v.Write(st, base, val, allowOpen); RETURN
		END;
		IF (gt # NIL) & (gt IS T.Pointer) THEN Unsup("pointer type guard", target.line); RETURN END;
		Fail("assignment to a type-guarded designator is not supported", target.line, target.col)
	END WriteGuarded;

	PROCEDURE (v: Verifier) WriteImpl (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;
		VAR cur, base, idx: Value; f: T.Field; fields: Map; term: Str; arr: ArrVal;
	BEGIN
		IF ~Ok() THEN RETURN END;
		WITH target: A.Ident DO
			cur := Get(st.env, target.name^);
			IF cur = NIL THEN Fail("cannot assign: not a variable", target.line, target.col); RETURN END;
			IF (cur IS ArrVal) & cur.type(T.Array).open & (val IS ArrVal) & ~allowOpen THEN
				Fail("assignment to a whole open array is not supported", target.line, target.col); RETURN
			END;
			RequireValue(cur.type, val, target);
			IF ~Ok() THEN RETURN END;
			IF (cur IS RecVal) & (val IS RecVal) & (val(RecVal).inexact # cur(RecVal).inexact) THEN
				val := NewRec(val(RecVal).fields, val.type, cur(RecVal).inexact)
			END;
			st.env.Put(target.name^, val)
		| target: A.Field DO
			base := v.Eval(target.base, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN END;
			IF (base IS Scalar) & (base.type IS T.Pointer) THEN Unsup("pointer field write", target.line); RETURN END;
			IF ~(base IS RecVal) THEN Fail("field selection on a non-record value", target.line, target.col); RETURN END;
			f := base.type(T.Record).FieldOf(target.name^);
			IF ~T.Ok() THEN RETURN END;
			IF f = NIL THEN Fail("record has no such field", target.line, target.col); RETURN END;
			RequireValue(f.type, val, target);
			IF ~Ok() THEN RETURN END;
			fields := ObvScopes.CopyMap(base(RecVal).fields); fields.Put(target.name^, val);
			v.Write(st, target.base, NewRec(fields, base.type, base(RecVal).inexact), allowOpen)
		| target: A.Index DO
			base := v.Eval(target.base, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN END;
			IF ~(base IS ArrVal) THEN Fail("indexing a non-array value", target.line, target.col); RETURN END;
			term := RequireInt(v.Eval(target.index, st.env, st.asm, Cx(TRUE)), target.index);
			IF ~Ok() THEN RETURN END;
			arr := base(ArrVal);
			v.AddBounds(arr, term, target.line, target.col, st.asm);
			IF ~ValueMatches(arr.type(T.Array).elem, val) THEN Fail("array element assignment: wrong type", target.line, target.col); RETURN END;
			v.Write(st, target.base, Update(arr, term, val), TRUE)
		| target: A.TypeGuard DO v.WriteGuarded(st, target, target.base, target.typeName, val, allowOpen)
		| target: A.CallExpr DO
			IF (target.args.len = 1) & (target.args.Get(0) IS A.Ident) & v.IsGuardCall(target, st.env) THEN
				v.WriteGuarded(st, target, target.callee, target.args.Get(0)(A.Ident).name, val, allowOpen)
			ELSE Unsup("assignment target", target.line)
			END
		ELSE
			Unsup("assignment target", target.line)
		END
	END WriteImpl;

	PROCEDURE (v: Verifier) Write (st: State; target: A.Expr; val: Value; allowOpen: BOOLEAN), NEW;
	BEGIN
		v.WriteImpl(st, target, val, allowOpen);
		IF Ok() THEN v.Compact(st, target) END
	END Write;

	PROCEDURE ContainsIndex (e: A.Expr): BOOLEAN;
	BEGIN
		LOOP
			IF e IS A.Index THEN RETURN TRUE
			ELSIF e IS A.Field THEN e := e(A.Field).base
			ELSE RETURN FALSE
			END
		END
	END ContainsIndex;

	PROCEDURE (v: Verifier) PrefixValues (e: A.Expr; st: State; out: A.List), NEW;
		VAR val: Value;
	BEGIN
		IF e IS A.Ident THEN
			val := v.Eval(e, st.env, st.asm, Cx(FALSE));
			IF val IS RecVal THEN out.Add(val) END
		ELSIF e IS A.Field THEN
			v.PrefixValues(e(A.Field).base, st, out);
			IF ~ContainsIndex(e(A.Field).base) THEN
				val := v.Eval(e, st.env, st.asm, Cx(FALSE));
				IF val IS RecVal THEN out.Add(val) END
			END
		ELSIF e IS A.Index THEN v.PrefixValues(e(A.Index).base, st, out)
		END
	END PrefixValues;

	PROCEDURE (v: Verifier) CheckAssignmentInvariants (st: State; target: A.Expr), NEW;
		VAR vals, nodes, all: A.List; i, j: INTEGER;
	BEGIN
		IF ~Ok() THEN RETURN END;
		vals := A.NewList(); v.PrefixValues(target, st, vals); all := A.NewList();
		FOR i := 0 TO vals.len - 1 DO
			nodes := v.InvariantNodes(vals.Get(i)(Value));
			FOR j := 0 TO nodes.len - 1 DO IF ~Contains(all, nodes.Get(j)) THEN all.Add(nodes.Get(j)) END END
		END;
		IF all.len > 0 THEN v.AssertInvariantsOfNodes(all, st.env, st.asm, target.line, target.col, TRUE) END
	END CheckAssignmentInvariants;

	(* --- изменяемые переменные -------------------------------------------- *)

	PROCEDURE (v: Verifier) WriteName (target: A.Expr; out: Map), NEW;
		VAR root: A.Ident;
	BEGIN
		IF Sm.OnHeap(v.m, v.p, target) THEN Unsup("write to the heap", target.line); RETURN END;
		root := Sm.RootIdent(target);
		IF root # NIL THEN out.Put(root.name^, NIL) END
	END WriteName;

	PROCEDURE (v: Verifier) Indirect (callee: A.Expr): BOOLEAN, NEW;
		VAR t: T.Type;
	BEGIN
		IF (callee IS A.Ident) & v.m.procs.Has(callee(A.Ident).name^) THEN RETURN FALSE END;
		IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) THEN
			IF callee(A.Field).base(A.Ident).name^ = "SYSTEM" THEN RETURN FALSE END
		END;
		t := Sm.DesignatorType(v.m, v.p, callee);
		IF (t # NIL) & (t IS T.Proc) THEN Unsup("procedure variable call", callee.line); RETURN TRUE END;
		RETURN FALSE
	END Indirect;

	PROCEDURE (v: Verifier) CalleeEffects (callee: C.ProcInfo; args: A.List; out: Map), NEW;
		VAR i: INTEGER;
	BEGIN
		IF callee.isImported THEN Unsup("imported procedure call", 0); RETURN END;
		C.InclKeys(out, callee.modified);
		IF callee.writesMemory THEN out.Put(memoryVar, NIL) END;
		IF callee.writesHeap THEN Unsup("procedure writes the heap", 0) END;
		FOR i := 0 TO MIN(callee.params.len, args.len) - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN v.WriteName(args.Get(i)(A.Expr), out) END
		END
	END CalleeEffects;

	PROCEDURE (mv: MVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
		VAR x: ANYPTR;
	BEGIN
		WITH e: A.CallExpr DO
			IF ~((e.callee IS A.Ident) & mv.v.m.procs.Has(e.callee(A.Ident).name^)) THEN
				IF mv.v.Indirect(e.callee) THEN END;
				RETURN
			END;
			x := mv.v.m.procs.Get(e.callee(A.Ident).name^);
			IF x # NIL THEN mv.v.CalleeEffects(x(C.ProcInfo), e.args, mv.out) END
		ELSE
		END
	END Visit;

	PROCEDURE (v: Verifier) Walk (body: A.List; out: Map), NEW;
		VAR i, j: INTEGER; s: A.Stmt; name: Str; callee: C.ProcInfo;
	BEGIN
		FOR i := 0 TO body.len - 1 DO
			s := body.Get(i)(A.Stmt);
			WITH s: A.Assign DO v.WriteName(s.target, out)
			| s: A.CallStmt DO
				IF (s.callee IS A.Ident) & C.IsBuiltinProcedure(s.callee(A.Ident).name^, v.m.procs) THEN
					name := s.callee(A.Ident).name;
					IF s.args.len > 0 THEN v.WriteName(s.args.Get(0)(A.Expr), out) END;
					IF (name^ = "UNPK") & (s.args.len > 1) THEN v.WriteName(s.args.Get(1)(A.Expr), out) END;
					IF name^ = "NEW" THEN Unsup("NEW", s.line) END
				ELSIF (s.callee IS A.Field) & (s.callee(A.Field).base IS A.Ident) & (s.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
					Unsup("SYSTEM", s.line)
				ELSIF (s.callee IS A.Ident) & v.m.invariantProcs.Has(s.callee(A.Ident).name^) THEN
				ELSIF v.Indirect(s.callee) THEN
				ELSIF s.callee IS A.Ident THEN
					callee := Sm.ResolveProcName(v.m, s.callee(A.Ident).name, s.callee.line, s.callee.col);
					IF callee # NIL THEN v.CalleeEffects(callee, s.args, out) END
				ELSE Fail("method calls are not supported", s.callee.line, s.callee.col)
				END
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO v.Walk(s.branches.Get(j)(A.IfBranch).body, out) END;
				v.Walk(s.elseBody, out)
			| s: A.While DO v.Walk(s.body, out)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO v.Walk(s.branches.Get(j)(A.CaseBranch).body, out) END;
				v.Walk(s.elseBody, out)
			| s: A.For DO out.Put(s.var.name^, NIL); v.Walk(s.body, out)
			| s: A.Repeat DO v.Walk(s.body, out)
			ELSE
			END
		END
	END Walk;

	PROCEDURE (v: Verifier) ModifiedVars (stmts: A.List): Map, NEW;
		VAR out: Map; mv: MVis;
	BEGIN
		out := C.NewSet(); v.Walk(stmts, out);
		NEW(mv); mv.v := v; mv.out := out; ObvScopes.VisitStmtExprs(stmts, mv);
		RETURN out
	END ModifiedVars;

	(* --- операторы -------------------------------------------------------- *)

	PROCEDURE (v: Verifier) ExecIf (s: A.If; st: State): A.List, NEW;
		VAR res: A.List; rem, th, rest: State; i: INTEGER; br: A.IfBranch; cond: Str;
	BEGIN
		res := A.NewList(); rem := st;
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.IfBranch);
			cond := RequireBool(v.Eval(br.cond, rem.env, rem.asm, Cx(TRUE)), br.cond);
			IF ~Ok() THEN RETURN res END;
			th := Clone(rem); th.asm.Add(cond);
			res.AddAll(v.ExecBlock(br.body, th));
			rest := Clone(rem); rest.asm.Add(S.Not(cond)); rem := rest
		END;
		res.AddAll(v.ExecBlock(s.elseBody, rem));
		RETURN res
	END ExecIf;

	PROCEDURE (v: Verifier) LabelConst (e: A.Expr; kind: INTEGER; OUT x: LONGINT): BOOLEAN, NEW;
		VAR cv: C.ConstValue;
	BEGIN
		x := 0;
		cv := C.ConstEval(e, v.p.consts);
		IF ~T.Ok() OR (cv = NIL) THEN RETURN FALSE END;
		IF cv.type.kind # kind THEN Fail("CASE label has the wrong type", e.line, e.col); RETURN FALSE END;
		x := cv.int;
		RETURN TRUE
	END LabelConst;

	PROCEDURE (v: Verifier) ExecCase (s: A.Case; st: State): A.List, NEW;
		VAR val: Value; kind, i, j, k: INTEGER; term: Str; conds, bt, prev: Names; lo, hi: POINTER TO ARRAY OF LONGINT;
			nint: INTEGER; br: A.CaseBranch; lab: A.CaseLabel; a, b: LONGINT; res: A.List; bs: State; t: Str;
	BEGIN
		res := A.NewList();
		val := v.Eval(s.expr, st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN res END;
		IF ~(val IS Scalar) THEN Fail("CASE expression must be a scalar INTEGER or BOOLEAN", s.expr.line, s.expr.col); RETURN res END;
		kind := Kind(val);
		IF (kind # T.int) & (kind # T.char) THEN Fail("CASE expression must be an INTEGER or CHAR", s.expr.line, s.expr.col); RETURN res END;
		term := val(Scalar).term;
		conds := A.NewNames(); NEW(lo, 256); NEW(hi, 256); nint := 0;
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.CaseBranch); bt := A.NewNames();
			FOR j := 0 TO br.labels.len - 1 DO
				lab := br.labels.Get(j)(A.CaseLabel);
				IF ~v.LabelConst(lab.start, kind, a) THEN RETURN res END;
				b := a;
				IF lab.end # NIL THEN
					IF ~v.LabelConst(lab.end, kind, b) THEN RETURN res END;
					IF a > b THEN Fail("empty CASE label range", lab.start.line, lab.start.col); RETURN res END
				END;
				FOR k := 0 TO nint - 1 DO
					IF ~((b < lo[k]) OR (a > hi[k])) THEN Fail("overlapping CASE labels are not allowed", lab.start.line, lab.start.col); RETURN res END
				END;
				IF nint = LEN(lo^) THEN Unsup("too many CASE labels", s.line); RETURN res END;
				lo[nint] := a; hi[nint] := b; INC(nint);
				IF lab.end # NIL THEN
					bt.Add(S.And2(Cat("(>= ", term^, " ", S.Int(a)^, ")"), Cat("(<= ", term^, " ", S.Int(b)^, ")")))
				ELSE bt.Add(S.App("=", term, S.Int(a)))
				END
			END;
			IF bt.len = 0 THEN Fail("CASE branch has no labels", br.line, br.col); RETURN res END;
			conds.Add(S.Or(bt))
		END;
		IF ~s.hasElse THEN v.AddObligation(s.line, s.col, st.asm, S.Or(conds), New("CASE exhaustive")) END;
		prev := A.NewNames();
		FOR i := 0 TO s.branches.len - 1 DO
			br := s.branches.Get(i)(A.CaseBranch);
			bs := Clone(st);
			FOR j := 0 TO prev.len - 1 DO bs.asm.Add(S.Not(prev.Get(j))) END;
			t := conds.Get(i); bs.asm.Add(t);
			res.AddAll(v.ExecBlock(br.body, bs));
			prev.Add(t)
		END;
		IF s.hasElse THEN
			bs := Clone(st);
			FOR j := 0 TO prev.len - 1 DO bs.asm.Add(S.Not(prev.Get(j))) END;
			res.AddAll(v.ExecBlock(s.elseBody, bs))
		END;
		RETURN res
	END ExecCase;

	PROCEDURE (v: Verifier) Hint (IN name, suffix: ARRAY OF CHAR): Str, NEW;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.Add(name); b.Add(suffix);
		RETURN b.Done()
	END Hint;

	PROCEDURE (v: Verifier) ExecWhile (s: A.While; st: State): A.List, NEW;
		VAR lc: ObvRoles.LoopContract; err: ObvErrors.Error; i, j: INTEGER; inv: A.Assert; old: Map; term, cond, vh, vf: Str;
			head, exit, body, fin: State; mod: Map; names: Names; name: Str; x: ANYPTR; finals, res: A.List;
			vl, vc: INTEGER; sc: Ctx;
	BEGIN
		res := A.NewList();
		ObvRoles.GetLoopContract(s.body, s.loopAnnotation, s.line, s.col, lc, err);
		IF err # NIL THEN IF T.Ok() THEN T.SetErr(err) END; RETURN res END;
		IF (lc.variant = NIL) & (s.loopAnnotation # NIL) & s.loopAnnotation.pureNoVariant THEN Unsup("--pure loop", s.line); RETURN res END;
		FOR i := 0 TO lc.invariants.len - 1 DO
			inv := lc.invariants.Get(i)(A.Assert);
			old := NIL; IF inv.ghost THEN old := v.oldEnv END;
			term := RequireBool(v.Eval(inv.cond, st.env, st.asm, SpecCx(old, NIL, NIL)), inv.cond);
			v.AddObligation(inv.line, inv.col, st.asm, term, New("loop invariant entry"))
		END;
		IF ~Ok() THEN RETURN res END;
		head := Clone(st);
		mod := v.ModifiedVars(lc.body); names := C.SortedKeys(mod);
		IF ~Ok() THEN RETURN res END;
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := head.env.Get(name^);
			IF x # NIL THEN head.env.Put(name^, v.Havoc(x(Value), v.Hint(name^, "_loop")^)) END
		END;
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := head.env.Get(name^);
			IF (x # NIL) & (v.m.globals.Has(name^) OR IsParam(v.p, name^)) THEN v.AssumeInvariantsOfValue(x(Value), head.env, head.asm) END
		END;
		FOR i := 0 TO lc.invariants.len - 1 DO
			inv := lc.invariants.Get(i)(A.Assert);
			old := NIL; IF inv.ghost THEN old := v.oldEnv END;
			head.asm.Add(RequireBool(v.Eval(inv.cond, head.env, head.asm, SpecCx(old, NIL, NIL)), inv.cond))
		END;
		vh := NIL; vl := s.line; vc := s.col;
		IF lc.variant # NIL THEN
			IF lc.variantLine > 0 THEN vl := lc.variantLine; vc := lc.variantCol END;
			sc := Cx(FALSE);
			vh := RequireInt(v.Eval(lc.variant, head.env, head.asm, sc), lc.variant)
		END;
		cond := RequireBool(v.Eval(s.cond, head.env, head.asm, Cx(TRUE)), s.cond);
		IF ~Ok() THEN RETURN res END;
		exit := Clone(head); exit.asm.Add(S.Not(cond));
		body := Clone(head); body.asm.Add(cond);
		IF vh # NIL THEN v.AddObligation(vl, vc, body.asm, Cat("(>= ", vh^, " 0)", "", ""), New("loop variant non-negative")) END;
		finals := v.ExecBlock(lc.body, body);
		FOR j := 0 TO finals.len - 1 DO
			fin := finals.Get(j)(State);
			FOR i := 0 TO names.len - 1 DO
				name := names.Get(i); x := fin.env.Get(name^);
				IF (x # NIL) & (v.m.globals.Has(name^) OR IsParam(v.p, name^)) THEN
					v.AssertInvariantsOfValue(x(Value), fin.env, fin.asm, s.line, s.col, TRUE)
				END
			END;
			FOR i := 0 TO lc.invariants.len - 1 DO
				inv := lc.invariants.Get(i)(A.Assert);
				old := NIL; IF inv.ghost THEN old := v.oldEnv END;
				term := RequireBool(v.Eval(inv.cond, fin.env, fin.asm, SpecCx(old, NIL, NIL)), inv.cond);
				v.AddObligation(inv.line, inv.col, fin.asm, term, New("loop invariant preservation"))
			END;
			IF vh # NIL THEN
				vf := RequireInt(v.Eval(lc.variant, fin.env, fin.asm, Cx(FALSE)), lc.variant);
				v.AddObligation(vl, vc, fin.asm, S.App("<", vf, vh), New("loop variant decreases"))
			END
		END;
		res.Add(exit);
		RETURN res
	END ExecWhile;

	PROCEDURE NewIdent (IN name: ARRAY OF CHAR; line, col: INTEGER): A.Ident;
	BEGIN
		RETURN A.NewIdent(ObvStr.New(name), line, col)
	END NewIdent;

	PROCEDURE (v: Verifier) ExecFor (s: A.For; st: State): A.List, NEW;
		VAR ctrl: Str; cur: Value; mod: Map; startT, endT: Str; step: LONGINT; cv: C.ConstValue; b: Builder;
			sname, ename: Str; cond: A.BinOp; inv: A.Assert; inc: A.Assign; lit: A.IntLit; w: A.While; exits: A.List;
			i: INTEGER; out: State; op1, op2: ARRAY 4 OF CHAR;
	BEGIN
		exits := A.NewList();
		ctrl := s.var.name; cur := Get(st.env, ctrl^);
		IF cur = NIL THEN Fail("FOR control variable is not a variable", s.var.line, s.var.col); RETURN exits END;
		IF Kind(cur) # T.int THEN Fail("FOR control variable must have type INTEGER", s.var.line, s.var.col); RETURN exits END;
		mod := v.ModifiedVars(s.body);
		IF mod.Has(ctrl^) THEN Fail("the FOR control variable must not be modified inside the loop body", s.var.line, s.var.col); RETURN exits END;
		startT := RequireInt(v.Eval(s.start, st.env, st.asm, Cx(TRUE)), s.start);
		endT := RequireInt(v.Eval(s.end, st.env, st.asm, Cx(TRUE)), s.end);
		IF ~Ok() THEN RETURN exits END;
		IF s.step = NIL THEN step := 1
		ELSE
			cv := C.ConstEval(s.step, v.p.consts);
			IF ~T.Ok() THEN RETURN exits END;
			IF cv.type.kind # T.int THEN Fail("FOR BY step must be an INTEGER constant", s.step.line, s.step.col); RETURN exits END;
			step := cv.int;
			IF step = 0 THEN Fail("FOR BY step must not be zero", s.step.line, s.step.col); RETURN exits END
		END;
		INC(v.forCounter);
		b := ObvStr.NewBuilder(); b.Add("$for_start_"); b.Int(v.forCounter); sname := b.Done();
		b := ObvStr.NewBuilder(); b.Add("$for_end_"); b.Int(v.forCounter); ename := b.Done();
		st.env.Put(sname^, NewScalar(startT, T.intT));
		st.env.Put(ename^, NewScalar(endT, T.intT));
		st.env.Put(ctrl^, NewScalar(startT, T.intT));
		IF step > 0 THEN op1 := "<="; op2 := ">=" ELSE op1 := ">="; op2 := "<=" END;
		cond := A.NewBinOp(ObvStr.New(op1), NewIdent(ctrl^, s.var.line, s.var.col), NewIdent(ename^, s.line, s.col), s.line, s.col);
		NEW(inv); inv.cond := A.NewBinOp(ObvStr.New(op2), NewIdent(ctrl^, s.var.line, s.var.col), NewIdent(sname^, s.line, s.col), s.line, s.col);
		inv.trap := NIL; inv.tag := ObvStr.New("loop invariant"); inv.ghost := FALSE; A.SetPos(inv, s.line, s.col);
		NEW(lit); lit.value := step; A.SetPos(lit, s.line, s.col);
		NEW(inc); inc.target := NewIdent(ctrl^, s.var.line, s.var.col);
		inc.value := A.NewBinOp(ObvStr.New("+"), NewIdent(ctrl^, s.var.line, s.var.col), lit, s.line, s.col); A.SetPos(inc, s.line, s.col);
		NEW(w); w.cond := cond; w.body := A.NewList(); w.body.Add(inv); w.body.AddAll(s.body); w.body.Add(inc);
		w.loopAnnotation := NIL; A.SetPos(w, s.line, s.col);
		exits := v.ExecWhile(w, st);
		FOR i := 0 TO exits.len - 1 DO
			out := exits.Get(i)(State);
			IF out.env.Has(ctrl^) THEN out.env.Put(ctrl^, v.Fresh(T.intT, v.Hint(ctrl^, "_for_post")^, NIL, NIL)) END
		END;
		RETURN exits
	END ExecFor;

	PROCEDURE (v: Verifier) ExecRepeat (s: A.Repeat; st: State): A.List, NEW;
		VAR w: A.While; lc: ObvRoles.LoopContract; err: ObvErrors.Error; firsts, res: A.List; i: INTEGER;
	BEGIN
		res := A.NewList();
		NEW(w); w.cond := A.NewUnOp(ObvStr.New("~"), s.cond, s.cond.line, s.cond.col); w.body := s.body;
		w.loopAnnotation := s.loopAnnotation; A.SetPos(w, s.line, s.col);
		ObvRoles.GetLoopContract(w.body, w.loopAnnotation, w.line, w.col, lc, err);
		IF err # NIL THEN IF T.Ok() THEN T.SetErr(err) END; RETURN res END;
		firsts := v.ExecBlock(lc.body, st);
		FOR i := 0 TO firsts.len - 1 DO res.AddAll(v.ExecWhile(w, firsts.Get(i)(State))) END;
		RETURN res
	END ExecRepeat;

	PROCEDURE ChainOf (e: A.Expr; OUT root: Str; chain: Names): BOOLEAN;
		VAR rev: Names; i: INTEGER;
	BEGIN
		rev := A.NewNames();
		LOOP
			IF e IS A.Index THEN rev.Add(ObvStr.New("[]")); e := e(A.Index).base
			ELSIF e IS A.Field THEN rev.Add(e(A.Field).name); e := e(A.Field).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		IF ~(e IS A.Ident) THEN root := NIL; RETURN FALSE END;
		root := e(A.Ident).name;
		FOR i := rev.len - 1 TO 0 BY -1 DO chain.Add(rev.Get(i)) END;
		RETURN TRUE
	END ChainOf;

	PROCEDURE ChainsAlias (ra: Str; ca: Names; rb: Str; cb: Names): BOOLEAN;
		VAR i: INTEGER; a, b: Str;
	BEGIN
		IF ra^ # rb^ THEN RETURN FALSE END;
		FOR i := 0 TO MIN(ca.len, cb.len) - 1 DO
			a := ca.Get(i); b := cb.Get(i);
			IF (a^ # b^) & (a^ # "[]") & (b^ # "[]") THEN RETURN FALSE END
		END;
		RETURN TRUE
	END ChainsAlias;

	PROCEDURE (v: Verifier) Freeze (e: A.Expr; env: Map; asm: Names): A.Expr, NEW;
		VAR f: A.Field; ix: A.Index; fr: Frozen; base: A.Expr; val: Value;
	BEGIN
		IF (e IS A.Ident) OR (e IS Frozen) THEN RETURN e END;
		IF e IS A.Field THEN
			base := v.Freeze(e(A.Field).base, env, asm);
			val := v.Eval(base, env, asm, Cx(FALSE));
			NEW(f); f.base := base; f.name := e(A.Field).name; A.SetPos(f, e.line, e.col);
			RETURN f
		ELSIF e IS A.Index THEN
			base := v.Freeze(e(A.Index).base, env, asm);
			NEW(fr); fr.value := v.Eval(e(A.Index).index, env, asm, Cx(FALSE)); A.SetPos(fr, e(A.Index).index.line, e(A.Index).index.col);
			NEW(ix); ix.base := base; ix.index := fr; A.SetPos(ix, e.line, e.col);
			RETURN ix
		END;
		Unsup("VAR actual", e.line);
		RETURN e
	END Freeze;

	PROCEDURE (v: Verifier) ExecCall (calleeE: A.Expr; args: A.List; st: State; line, col: INTEGER), NEW;
		VAR callee: C.ProcInfo; vals, chains, roots, fargs: A.List; i, j: INTEGER; f: T.Param; val, res, post: Value; root: Str;
			chain: Names; preG, preEnv, postEnv, oldEnv, postVals: Map; req: A.Expr; term: Str; b: Builder;
			havoc: Map; names: Names; name: Str; x: ANYPTR; arg: A.Expr; lenOv: Str; rb: T.Name;
	BEGIN
		IF ~(calleeE IS A.Ident) THEN Fail("method calls are not supported", calleeE.line, calleeE.col); RETURN END;
		callee := Sm.ResolveProcName(v.m, calleeE(A.Ident).name, calleeE.line, calleeE.col);
		IF ~Ok() OR (callee = NIL) THEN RETURN END;
		IF callee.isImported THEN Unsup("imported procedure call", line); RETURN END;
		IF callee.isModuleBody THEN Fail("cannot call the module body", calleeE.line, calleeE.col); RETURN END;
		IF args.len # callee.params.len THEN Fail("wrong number of arguments", line, col); RETURN END;
		vals := A.NewList(); chains := A.NewList(); roots := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := args.Get(i)(A.Expr);
			val := v.EvalArg(arg, f.type, st.env, st.asm, TRUE, NIL);
			IF ~Ok() THEN RETURN END;
			IF ~FormalAccepts(f, val) THEN Fail("argument type", arg.line, arg.col); RETURN END;
			IF f.byVar THEN
				IF Sm.OnHeap(v.m, v.p, arg) THEN Unsup("VAR actual on the heap", arg.line); RETURN END;
				chain := A.NewNames();
				IF ~ChainOf(arg, root, chain) THEN Fail("a VAR argument must be a variable designator", arg.line, arg.col); RETURN END;
				chains.Add(chain); roots.Add(T.Box(root))
			ELSE chains.Add(NIL); roots.Add(NIL)
			END;
			vals.Add(val)
		END;
		fargs := A.NewList();
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN fargs.Add(v.Freeze(args.Get(i)(A.Expr), st.env, st.asm))
			ELSE fargs.Add(args.Get(i))
			END
		END;
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF roots.Get(i) # NIL THEN
				FOR j := i + 1 TO callee.params.len - 1 DO
					IF (roots.Get(j) # NIL) & ChainsAlias(roots.Get(i)(T.Name).s, chains.Get(i)(Names),
							roots.Get(j)(T.Name).s, chains.Get(j)(Names)) THEN
						Fail("aliasing VAR arguments are not supported", fargs.Get(j)(A.Expr).line, fargs.Get(j)(A.Expr).col); RETURN
					END
				END
			END
		END;
		FOR i := 0 TO vals.len - 1 DO v.AssertInvariantsOfValue(vals.Get(i)(Value), st.env, st.asm, line, col, TRUE) END;
		preG := v.GlobalsWithMemory(st.env);
		IF EntryPoint(callee) THEN v.CheckModuleInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^) END;
		v.CheckGlobalInvariant(st, line, col, Cat("call of ", callee.name^, "", "", "")^);
		preEnv := ObvScopes.CopyMap(preG);
		FOR i := 0 TO callee.params.len - 1 DO preEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		FOR i := 0 TO callee.contract.requires.len - 1 DO
			req := callee.contract.requires.Get(i)(A.Expr);
			term := RequireBool(v.Eval(req, preEnv, st.asm, SpecCx(NIL, NIL, callee.consts)), req);
			b := ObvStr.NewBuilder(); b.Add("precondition #"); b.Int(i + 1); b.Add(" of "); b.AddStr(callee.name);
			v.AddObligation(line, col, st.asm, term, b.Done())
		END;
		IF ~Ok() THEN RETURN END;
		havoc := C.NewSet(); C.InclKeys(havoc, callee.modified);
		FOR i := 0 TO callee.params.len - 1 DO
			IF (roots.Get(i) # NIL) & v.m.globals.Has(roots.Get(i)(T.Name).s^) THEN havoc.Put(roots.Get(i)(T.Name).s^, NIL) END
		END;
		names := C.SortedKeys(havoc);
		FOR i := 0 TO names.len - 1 DO
			name := names.Get(i); x := v.m.globals.Get(name^);
			b := ObvStr.NewBuilder(); b.Add("_post_"); b.AddStr(callee.name);
			IF x = NIL THEN
				IF name^ = memoryVar THEN (* writes_memory: ниже *)
				ELSIF st.env.Has(name^) & ~v.p.locals.Has(name^) & ~IsParam(v.p, name^) THEN
					st.env.Put(name^, v.Havoc(Get(st.env, name^), v.Hint(name^, b.Done()^)^))
				ELSIF st.env.Has(name^) & callee.outer.Has(name^) THEN
					st.env.Put(name^, v.Havoc(Get(st.env, name^), v.Hint(name^, b.Done()^)^))
				END
			ELSE
				st.env.Put(name^, v.Fresh(x(C.VarInfo).type, v.Hint(name^, b.Done()^)^, NIL, NIL))
			END
		END;
		IF callee.writesHeap OR callee.writesMemory THEN Unsup("heap/SYSTEM memory effects", line); RETURN END;
		postVals := ObvMap.New();
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); arg := fargs.Get(i)(A.Expr);
			IF ~f.byVar THEN postVals.Put(f.name^, vals.Get(i))
			ELSE
				root := roots.Get(i)(T.Name).s;
				IF v.m.globals.Has(root^) THEN
					post := v.Eval(arg, st.env, st.asm, Cx(TRUE));
					RequireValue(f.type, post, arg);
					postVals.Put(f.name^, post)
				ELSE
					val := vals.Get(i)(Value); lenOv := NIL;
					IF val IS ArrVal THEN lenOv := val(ArrVal).length END;
					b := ObvStr.NewBuilder(); b.Add("_post_"); b.AddStr(callee.name);
					post := v.Fresh(val.type, v.Hint(f.name^, b.Done()^)^, NIL, lenOv);
					v.Write(st, arg, post, TRUE);
					postVals.Put(f.name^, post)
				END
			END;
			IF ~Ok() THEN RETURN END
		END;
		postEnv := v.GlobalsWithMemory(st.env);
		FOR i := 0 TO callee.params.len - 1 DO
			f := callee.params.Get(i)(T.Param); postEnv.Put(f.name^, postVals.Get(f.name^))
		END;
		oldEnv := ObvScopes.CopyMap(preG);
		FOR i := 0 TO callee.params.len - 1 DO oldEnv.Put(callee.params.Get(i)(T.Param).name^, vals.Get(i)) END;
		res := NIL;
		IF callee.ret # NIL THEN
			b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Char("_"); b.AddStr(callee.name); b.Add("_result");
			res := v.Fresh(callee.ret, b.Done()^, NIL, NIL)
		END;
		FOR i := 0 TO callee.contract.ensures.len - 1 DO
			req := callee.contract.ensures.Get(i)(A.Expr);
			st.asm.Add(RequireBool(v.Eval(req, postEnv, st.asm, SpecCx(oldEnv, res, callee.consts)), req))
		END;
		IF EntryPoint(callee) THEN v.AssumeModuleInvariant(st) END;
		v.AssumeGlobalInvariant(st);
		FOR i := 0 TO names.len - 1 DO
			x := st.env.Get(names.Get(i)^);
			IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		FOR i := 0 TO callee.params.len - 1 DO
			IF callee.params.Get(i)(T.Param).byVar THEN
				root := roots.Get(i)(T.Name).s; chain := chains.Get(i)(Names);
				post := v.Eval(fargs.Get(i)(A.Expr), st.env, st.asm, Cx(FALSE));
				v.AssumeInvariantsOfValue(post, st.env, st.asm);
				IF (chain.len > 0) & ~v.m.globals.Has(root^) & st.env.Has(root^) THEN
					v.AssertInvariantsOfValue(Get(st.env, root^), st.env, st.asm, line, col, TRUE)
				END
			END
		END;
		IF res # NIL THEN v.AssumeInvariantsOfValue(res, st.env, st.asm) END
	END ExecCall;

	PROCEDURE (v: Verifier) ExplicitInvariantCall (s: A.CallStmt; st: State): BOOLEAN, NEW;
		VAR x: ANYPTR; declared: T.Record; val: Value; info: Sm.InvariantInfo; terms: Names; i: INTEGER;
	BEGIN
		IF ~(s.callee IS A.Ident) THEN RETURN FALSE END;
		x := v.m.invariantProcs.Get(s.callee(A.Ident).name^);
		IF x = NIL THEN RETURN FALSE END;
		IF s.args.len # 1 THEN Fail("type invariant procedure takes exactly one argument", s.line, s.col); RETURN TRUE END;
		declared := x(Sm.InvariantInfo).record;
		val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(TRUE));
		IF ~Ok() THEN RETURN TRUE END;
		IF ~(val IS RecVal) OR ~val.type(T.Record).Extends(declared) THEN Fail("invariant procedure expects a record", s.line, s.col); RETURN TRUE END;
		info := v.InvariantFor(val.type);
		terms := v.EvaluateInvariant(info, val, st.env, st.asm);
		FOR i := 0 TO terms.len - 1 DO
			v.AddObligation(s.line, s.col, st.asm, terms.Get(i), Cat("type invariant ", info.record.name^, "", "", ""))
		END;
		AddAll(st.asm, terms);
		RETURN TRUE
	END ExplicitInvariantCall;

	PROCEDURE^ (v: Verifier) ExecStmt (s: A.Stmt; st: State): A.List, NEW;

	PROCEDURE One (st: State): A.List;
		VAR l: A.List;
	BEGIN
		l := A.NewList(); l.Add(st);
		RETURN l
	END One;

	PROCEDURE (v: Verifier) ExecReturn (s: A.Return; st: State): A.List, NEW;
		VAR res: Value;
	BEGIN
		IF v.p.isModuleBody THEN Fail("RETURN is not allowed in the module body", s.line, s.col); RETURN A.NewList() END;
		res := NIL;
		IF v.p.ret = NIL THEN
			IF s.value # NIL THEN Fail("procedure has no return type; RETURN must not have a value", s.line, s.col); RETURN A.NewList() END
		ELSE
			IF s.value = NIL THEN Fail("function must return a value", s.line, s.col); RETURN A.NewList() END;
			res := v.Eval(s.value, st.env, st.asm, Cx(TRUE));
			RequireValue(v.p.ret, res, s.value)
		END;
		IF Ok() THEN v.CheckPostconditions(st, res, s.line, s.col) END;
		RETURN A.NewList()
	END ExecReturn;

	PROCEDURE (v: Verifier) ExecStmt (s: A.Stmt; st: State): A.List, NEW;
		VAR val: Value; t: T.Type; role: INTEGER; err: ObvErrors.Error; term: Str; asg: A.Assign; bin: A.BinOp;
			amount: A.Expr; lit: A.IntLit; name: Str; op: ARRAY 2 OF CHAR; c: Ctx;
	BEGIN
		IF ~Ok() THEN RETURN A.NewList() END;
		WITH s: A.Assign DO
			IF v.StringConst(s.value, st.env) THEN Unsup("string constant", s.line); RETURN One(st) END;
			IF (s.value IS A.Ident) & ~st.env.Has(s.value(A.Ident).name^) & v.p.consts.Has(s.value(A.Ident).name^) THEN
				t := Sm.DesignatorType(v.m, v.p, s.target);
				IF (t # NIL) & (t IS T.Array) & T.IsPrimKind(t(T.Array).elem, T.char) THEN Unsup("string constant", s.line); RETURN One(st) END
			END;
			IF (s.value IS A.StrLit) & ((ObvStr.Len(s.value(A.StrLit).value^) # 1) OR (Sm.DesignatorType(v.m, v.p, s.target) IS T.Array)) THEN
				Unsup("string assignment", s.line); RETURN One(st)
			END;
			val := v.Eval(s.value, st.env, st.asm, Cx(TRUE));
			IF ~Ok() THEN RETURN One(st) END;
			IF (val IS ArrVal) & val.type(T.Array).open THEN Unsup("open array assignment", s.line); RETURN One(st) END;
			v.Write(st, s.target, val, FALSE);
			v.CheckAssignmentInvariants(st, s.target);
			RETURN One(st)
		| s: A.Assert DO
			ObvRoles.AssertRole(s, role, err);
			IF err # NIL THEN IF T.Ok() THEN T.SetErr(err) END; RETURN One(st) END;
			c := Cx(TRUE); c.allowSpec := TRUE;
			val := v.Eval(s.cond, st.env, st.asm, c);
			term := RequireBool(val, s.cond);
			IF s.tag # NIL THEN v.AddObligation(s.line, s.col, st.asm, term, Cat("ASSERT (", s.tag^, ")", "", ""))
			ELSE v.AddObligation(s.line, s.col, st.asm, term, New("ASSERT"))
			END;
			RETURN One(st)
		| s: A.If DO RETURN v.ExecIf(s, st)
		| s: A.While DO RETURN v.ExecWhile(s, st)
		| s: A.Case DO RETURN v.ExecCase(s, st)
		| s: A.For DO RETURN v.ExecFor(s, st)
		| s: A.Repeat DO RETURN v.ExecRepeat(s, st)
		| s: A.CallStmt DO
			IF (s.callee IS A.Ident) & C.IsBuiltinProcedure(s.callee(A.Ident).name^, v.m.procs) THEN
				name := s.callee(A.Ident).name;
				IF (name^ # "INC") & (name^ # "DEC") THEN Unsup("predeclared procedure", s.line); RETURN One(st) END;
				IF (s.args.len < 1) OR (s.args.len > 2) THEN Fail("INC/DEC expects one or two arguments", s.line, s.col); RETURN One(st) END;
				val := v.Eval(s.args.Get(0)(A.Expr), st.env, st.asm, Cx(FALSE));
				term := RequireInt(val, s.args.Get(0)(A.Expr));
				IF ~Ok() THEN RETURN One(st) END;
				IF s.args.len = 2 THEN amount := s.args.Get(1)(A.Expr)
				ELSE NEW(lit); lit.value := 1; A.SetPos(lit, s.line, s.col); amount := lit
				END;
				IF name^ = "INC" THEN op := "+" ELSE op := "-" END;
				bin := A.NewBinOp(ObvStr.New(op), s.args.Get(0)(A.Expr), amount, s.line, s.col);
				NEW(asg); asg.target := s.args.Get(0)(A.Expr); asg.value := bin; A.SetPos(asg, s.line, s.col);
				RETURN v.ExecStmt(asg, st)
			END;
			IF v.ExplicitInvariantCall(s, st) THEN RETURN One(st) END;
			IF (s.callee IS A.Field) & (s.callee(A.Field).base IS A.Ident) & (s.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				Unsup("SYSTEM", s.line); RETURN One(st)
			END;
			IF (s.callee IS A.Ident) & st.env.Has(s.callee(A.Ident).name^) THEN
				t := Sm.VariableType(v.m, v.p, s.callee(A.Ident).name);
				IF (t # NIL) & (t IS T.Proc) THEN Unsup("procedure variable call", s.line); RETURN One(st) END
			ELSIF ~(s.callee IS A.Ident) THEN
				t := Sm.DesignatorType(v.m, v.p, s.callee);
				IF (t # NIL) & (t IS T.Proc) THEN Unsup("procedure variable call", s.line); RETURN One(st) END
			END;
			v.ExecCall(s.callee, s.args, st, s.line, s.col);
			RETURN One(st)
		| s: A.Return DO RETURN v.ExecReturn(s, st)
		ELSE
			Fail("unsupported statement", s.line, s.col); RETURN A.NewList()
		END
	END ExecStmt;

	PROCEDURE (v: Verifier) ExecBlock (stmts: A.List; st: State): A.List, NEW;
		VAR states, next: A.List; i, j: INTEGER;
	BEGIN
		states := One(st);
		FOR i := 0 TO stmts.len - 1 DO
			next := A.NewList();
			FOR j := 0 TO states.len - 1 DO next.AddAll(v.ExecStmt(stmts.Get(i)(A.Stmt), states.Get(j)(State))) END;
			states := next;
			IF (states.len = 0) OR ~Ok() THEN RETURN states END
		END;
		RETURN states
	END ExecBlock;

	(* --- процедура ---------------------------------------------------------- *)

	PROCEDURE NewVerifier (m: Sm.ModuleInfo; p: C.ProcInfo; overflow: BOOLEAN; dyn: Map): Verifier;
		VAR v: Verifier;
	BEGIN
		NEW(v); v.m := m; v.p := p; v.b := S.NewBuilder(); v.factNames := A.NewNames(); v.factTerms := A.NewNames();
		v.obligations := A.NewList(); v.qCounter := 0; v.forCounter := 0; v.overflow := overflow; v.dyn := dyn;
		v.helpersUsed := ObvMap.New(); v.specStack := A.NewNames();
		IF v.dyn = NIL THEN v.dyn := ObvMap.New() END;
		RETURN v
	END NewVerifier;

	PROCEDURE ZeroOf (t: T.Type): Str;
		VAR z: Str;
	BEGIN
		IF t IS T.Array THEN
			z := ZeroOf(t(T.Array).elem); IF z = NIL THEN RETURN NIL END;
			RETURN Cat("((as const ", Sort(t)^, ") ", z^, ")")
		ELSIF Sort(t)^ = "Int" THEN RETURN New("0")
		ELSIF Sort(t)^ = "Bool" THEN RETURN New("false")
		END;
		RETURN NIL
	END ZeroOf;

	PROCEDURE ZeroFacts (val: Value; asm: Names);
		VAR fl: A.List; z: Str; i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		IF (val IS ArrVal) & (val(ArrVal).cols # NIL) THEN
			fl := Fields(InnermostRecord(val.type));
			FOR i := 0 TO fl.len - 1 DO ZeroFacts(Get(val(ArrVal).cols, fl.Get(i)(T.Field).name^), asm) END
		ELSIF (val IS Scalar) OR (val IS ArrVal) THEN
			z := ZeroOf(val.type); IF z # NIL THEN asm.Add(S.App("=", TermOf(val), z)) END
		ELSIF val IS RecVal THEN
			fl := Fields(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				x := val(RecVal).fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN ZeroFacts(x(Value), asm) END
			END
		END
	END ZeroFacts;

	PROCEDURE (v: Verifier) InitialEnv (asm: Names): Map, NEW;
		VAR env: Map; n: Names; i: INTEGER; x: ANYPTR; prm: T.Param; t: T.Type; mv: MemVal; b: Builder;
	BEGIN
		env := ObvMap.New();
		n := C.Keys(v.m.globals);
		FOR i := 0 TO n.len - 1 DO
			t := v.m.globals.Get(n.Get(i)^)(C.VarInfo).type;
			IF ~(t IS T.Unsupported) THEN env.Put(n.Get(i)^, v.Fresh(t, v.Hint(n.Get(i)^, "")^, NIL, NIL)) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); t := prm.type;
			x := v.dyn.Get(prm.name^); IF x # NIL THEN t := x(T.Type) END;
			env.Put(prm.name^, v.Fresh(t, v.Hint(prm.name^, "")^, asm, NIL))
		END;
		IF v.m.importedVars.Count() > 0 THEN Unsup("imported variables", 0) END;
		n := C.Keys(v.p.outer);
		FOR i := 0 TO n.len - 1 DO
			env.Put(n.Get(i)^, v.Fresh(v.p.outer.Get(n.Get(i)^)(C.VarInfo).type, v.Hint(n.Get(i)^, "")^, NIL, NIL))
		END;
		IF v.p.isModuleBody & (v.m.globalInvariants.len > 0) THEN
			n := C.Keys(v.m.globals);
			FOR i := 0 TO n.len - 1 DO x := env.Get(n.Get(i)^); IF x # NIL THEN ZeroFacts(x(Value), asm) END END
		END;
		n := C.Keys(v.p.locals);
		FOR i := 0 TO n.len - 1 DO
			env.Put(n.Get(i)^, v.Fresh(v.p.locals.Get(n.Get(i)^)(C.VarInfo).type, v.Hint(n.Get(i)^, "")^, NIL, NIL))
		END;
		NEW(mv); b := ObvStr.NewBuilder(); b.AddStr(v.p.name); b.Add("_memory");
		mv.term := v.b.Declare(b.Done()^, "(Array Int Int)"); env.Put(memoryVar, mv);
		RETURN env
	END InitialEnv;

	PROCEDURE (v: Verifier) Verify, NEW;
		VAR asm: Names; env: Map; st: State; pre: Map; i: INTEGER; req: A.Expr; n: Names; x: ANYPTR; prm: T.Param;
			states: A.List; s: State;
	BEGIN
		asm := A.NewNames(); env := v.InitialEnv(asm);
		IF ~Ok() THEN RETURN END;
		st := NewState(env, CopyNames(asm));
		v.oldEnv := v.ContractEnv(st.env); pre := v.ContractEnv(st.env);
		FOR i := 0 TO v.p.contract.requires.len - 1 DO
			req := v.p.contract.requires.Get(i)(A.Expr);
			st.asm.Add(RequireBool(v.Eval(req, pre, st.asm, SpecCx(NIL, NIL, NIL)), req))
		END;
		IF EntryPoint(v.p) THEN v.AssumeModuleInvariant(st) END;
		IF ~v.p.isModuleBody THEN v.AssumeGlobalInvariant(st)
		ELSIF v.m.objectInvariants.len > 0 THEN Unsup("object invariants", 0)
		END;
		n := C.Keys(v.m.globals);
		FOR i := 0 TO n.len - 1 DO
			x := st.env.Get(n.Get(i)^); IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		FOR i := 0 TO v.p.params.len - 1 DO
			prm := v.p.params.Get(i)(T.Param); x := st.env.Get(prm.name^);
			IF x # NIL THEN v.AssumeInvariantsOfValue(x(Value), st.env, st.asm) END
		END;
		IF ~Ok() THEN RETURN END;
		states := v.ExecBlock(v.p.body, st);
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO states.len - 1 DO
			s := states.Get(i)(State);
			IF ~v.p.isModuleBody & (v.p.ret # NIL) THEN
				v.AddObligation(v.p.line, v.p.col, s.asm, New("false"), New("missing return"))
			ELSE v.CheckPostconditions(s, NIL, v.p.line, v.p.col)
			END
		END
	END Verify;

	(* --- модуль -------------------------------------------------------------- *)

	PROCEDURE AddRecord (t: T.Type; out: A.List);
		VAR i: INTEGER; r: T.Record;
	BEGIN
		IF t = NIL THEN RETURN END;
		IF (t IS T.Pointer) OR (t IS T.Proc) THEN Unsup("pointer or procedure types", 0); RETURN END;
		IF t IS T.Record THEN
			r := t(T.Record);
			IF Contains(out, r) THEN RETURN END;
			out.Add(r);
			IF r.base # NIL THEN AddRecord(r.base, out) END;
			FOR i := 0 TO r.fields.len - 1 DO AddRecord(r.fields.Get(i)(T.Field).type, out) END
		ELSIF t IS T.Array THEN AddRecord(t(T.Array).elem, out)
		END
	END AddRecord;

	PROCEDURE AddMapTypes (m: Map; vars: BOOLEAN; out: A.List);
		VAR i: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT;
	BEGIN
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, x, n) & (x # NIL) THEN
				IF vars THEN AddRecord(x(C.VarInfo).type, out)
				ELSIF x IS T.Type THEN AddRecord(x(T.Type), out)
				END
			END
		END
	END AddMapTypes;

	PROCEDURE CollectRecordTypes (m: Sm.ModuleInfo): A.List;
		VAR out: A.List; i, j: INTEGER; k: ObvMap.Key; x: ANYPTR; n: LONGINT; p: C.ProcInfo;
	BEGIN
		out := A.NewList();
		AddMapTypes(m.types, FALSE, out); AddMapTypes(m.globals, TRUE, out);
		FOR i := 0 TO m.procs.Slots() - 1 DO
			IF m.procs.At(i, k, x, n) THEN
				p := x(C.ProcInfo);
				IF ~p.isImported THEN
					FOR j := 0 TO p.params.len - 1 DO AddRecord(p.params.Get(j)(T.Param).type, out) END;
					AddRecord(p.ret, out); AddMapTypes(p.locals, TRUE, out); AddMapTypes(p.types, FALSE, out)
				END
			END
		END;
		AddMapTypes(m.moduleBody.types, FALSE, out);
		RETURN out
	END CollectRecordTypes;

	PROCEDURE NewReport (name: Str; body: BOOLEAN; v: Verifier): Report;
		VAR r: Report;
	BEGIN
		NEW(r); r.name := name; r.moduleBody := body; r.obligations := v.obligations; r.builder := v.b;
		r.procName := v.p.name; r.helpersUsed := v.helpersUsed;
		RETURN r
	END NewReport;

	PROCEDURE VerifyOne (m: Sm.ModuleInfo; p: C.ProcInfo; name: Str; dyn: Map; body, overflow: BOOLEAN; res: Result);
		VAR v: Verifier;
	BEGIN
		v := NewVerifier(m, p, overflow, dyn);
		v.Verify;
		IF Ok() THEN res.reports.Add(NewReport(name, body, v)) END
	END VerifyOne;

	PROCEDURE Variants (m: Sm.ModuleInfo; p: C.ProcInfo; recs: A.List; overflow: BOOLEAN; res: Result);
		VAR dp, exts: A.List; i, j, k: INTEGER; prm: T.Param; r, t: T.Record; idx: POINTER TO ARRAY OF INTEGER;
			dyn: Map; b: Builder; first, done: BOOLEAN; e: A.List;
	BEGIN
		dp := A.NewList(); exts := A.NewList();
		FOR i := 0 TO p.params.len - 1 DO
			prm := p.params.Get(i)(T.Param);
			IF prm.byVar & (prm.type IS T.Record) THEN
				e := A.NewList();
				FOR j := 0 TO recs.len - 1 DO
					r := recs.Get(j)(T.Record);
					IF r.Extends(prm.type(T.Record)) THEN
						k := e.len; e.Add(r);
						WHILE (k > 0) & (e.Get(k - 1)(T.Record).name^ > r.name^) DO e.Set(k, e.Get(k - 1)); DEC(k) END;
						e.Set(k, r)
					END
				END;
				IF e.len > 1 THEN dp.Add(prm); exts.Add(e) END
			END
		END;
		IF dp.len = 0 THEN VerifyOne(m, p, p.name, NIL, FALSE, overflow, res); RETURN END;
		NEW(idx, dp.len); FOR i := 0 TO dp.len - 1 DO idx[i] := 0 END;
		done := FALSE;
		WHILE ~done & Ok() DO
			dyn := ObvMap.New(); b := ObvStr.NewBuilder(); b.AddStr(p.name); first := TRUE;
			FOR i := 0 TO dp.len - 1 DO
				prm := dp.Get(i)(T.Param); t := exts.Get(i)(A.List).Get(idx[i])(T.Record);
				dyn.Put(prm.name^, t);
				IF t # prm.type THEN
					IF first THEN b.Add(" [") ELSE b.Add(", ") END; first := FALSE;
					b.AddStr(prm.name); b.Add(": "); b.AddStr(t.name)
				END
			END;
			IF ~first THEN b.Char("]") END;
			VerifyOne(m, p, b.Done(), dyn, FALSE, overflow, res);
			i := dp.len - 1;
			LOOP
				IF i < 0 THEN done := TRUE; EXIT END;
				INC(idx[i]);
				IF idx[i] < exts.Get(i)(A.List).len THEN EXIT END;
				idx[i] := 0; DEC(i)
			END
		END
	END Variants;

	PROCEDURE Strengthening (m: Sm.ModuleInfo; overflow: BOOLEAN; res: Result);
		VAR i, j: INTEGER; d, bi, info: Sm.InvariantInfo; cur: T.Record; p: C.ProcInfo; v: Verifier; env: Map; asm, terms: Names;
			g: Names; name: Str; b: Builder; val: Value;
	BEGIN
		FOR i := 0 TO m.typeInvariants.len - 1 DO
			IF Ok() THEN
				d := m.typeInvariants.Get(i)(Sm.InvariantInfo);
				bi := NIL; cur := d.record.base;
				WHILE (cur # NIL) & (bi = NIL) DO
					FOR j := 0 TO m.typeInvariants.len - 1 DO
						info := m.typeInvariants.Get(j)(Sm.InvariantInfo);
						IF info.record = cur THEN bi := info END
					END;
					cur := cur.base
				END;
				IF bi # NIL THEN
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add(" invariant strengthening ("); b.AddStr(d.procName); b.Char(")");
					name := b.Done();
					p := C.NewProcInfo(name, d.line, d.col); p.consts := m.constants; p.types := m.types;
					v := NewVerifier(m, p, overflow, NIL);
					env := ObvMap.New(); asm := A.NewNames(); g := C.Keys(m.globals);
					FOR j := 0 TO g.len - 1 DO
						b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add("_inv_"); b.AddStr(g.Get(j));
						env.Put(g.Get(j)^, v.Fresh(m.globals.Get(g.Get(j)^)(C.VarInfo).type, b.Done()^, NIL, NIL))
					END;
					FOR j := 0 TO g.len - 1 DO v.AssumeInvariantsOfValue(Get(env, g.Get(j)^), env, asm) END;
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add("_inv_value");
					val := v.Fresh(d.record, b.Done()^, NIL, NIL);
					AddAll(asm, v.EvaluateInvariant(d, val, env, asm));
					terms := v.EvaluateInvariant(bi, val, env, asm);
					b := ObvStr.NewBuilder(); b.AddStr(d.record.name); b.Add(" invariant implies "); b.AddStr(bi.record.name); b.Add(" invariant");
					FOR j := 0 TO terms.len - 1 DO v.AddObligation(d.line, d.col, asm, terms.Get(j), b.Done()) END;
					IF Ok() THEN res.reports.Add(NewReport(name, FALSE, v)) END
				END
			END
		END
	END Strengthening;

	PROCEDURE ApplyHelperDependencies* (m: Sm.ModuleInfo; res: Result);
	(** _apply_helper_dependencies после решателя: доказанные обязательства процедур,
		опирающихся на непроверенный помощник, становятся unknown (транзитивно). *)
		VAR bad: Map; names: Names; i, j, k: INTEGER; rep: Report; o: Obligation; changed, dep: BOOLEAN;
	BEGIN
		IF m.helperProcs.Count() = 0 THEN RETURN END;
		bad := ObvMap.New(); names := C.Keys(m.helperProcs);
		FOR i := 0 TO names.len - 1 DO
			FOR j := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(j)(Report);
				IF ~rep.moduleBody & (rep.procName^ = names.Get(i)^) THEN
					FOR k := 0 TO rep.obligations.len - 1 DO
						IF rep.obligations.Get(k)(Obligation).status # S.proved THEN bad.Put(names.Get(i)^, NIL) END
					END
				END
			END
		END;
		changed := TRUE;
		WHILE changed DO
			changed := FALSE;
			FOR j := 0 TO res.reports.len - 1 DO
				rep := res.reports.Get(j)(Report);
				dep := FALSE;
				IF rep.helpersUsed # NIL THEN
					FOR i := 0 TO names.len - 1 DO
						IF rep.helpersUsed.Has(names.Get(i)^) & bad.Has(names.Get(i)^) THEN dep := TRUE END
					END
				END;
				IF dep THEN
					FOR k := 0 TO rep.obligations.len - 1 DO
						o := rep.obligations.Get(k)(Obligation);
						IF o.status = S.proved THEN o.status := S.unknown END
					END;
					IF m.helperProcs.Has(rep.procName^) & ~bad.Has(rep.procName^) THEN
						bad.Put(rep.procName^, NIL); changed := TRUE
					END
				END
			END
		END
	END ApplyHelperDependencies;

	PROCEDURE VerifyModule* (m: Sm.ModuleInfo; overflow: BOOLEAN): Result;
	(** verify_module без решателя: отчёты с обязательствами в порядке Python. *)
		VAR res: Result; recs: A.List; i: INTEGER; p: C.ProcInfo; x: ANYPTR;
	BEGIN
		unsupported := NIL; T.SetErr(NIL);
		NEW(res); res.reports := A.NewList();
		recs := CollectRecordTypes(m);
		IF m.objectInvariants.len > 0 THEN Unsup("object invariants", 0) END;
		i := 0;
		WHILE Ok() & (i < m.procOrder.len) DO
			x := m.procs.Get(m.procOrder.Get(i)^); p := x(C.ProcInfo);
			Variants(m, p, recs, overflow, res);
			INC(i)
		END;
		IF Ok() & (m.moduleBody.body.len > 0) THEN VerifyOne(m, m.moduleBody, m.moduleBody.name, NIL, TRUE, overflow, res) END;
		IF Ok() THEN Strengthening(m, overflow, res) END;
		res.err := T.err; res.unsupported := unsupported;
		IF res.err # NIL THEN res.reports := A.NewList() END;
		RETURN res
	END VerifyModule;

END ObvVc.
