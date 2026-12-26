MODULE ObvSemCore;
(** Ядро семантического прохода (semantics.py, часть без анализа модуля):
	константы и их вычисление, разрешение типов, разбиение аннотаций на
	предложения, проверка выражений спецификаций, вывод типа определений
	спецификационных функций, сборка контракта. Ошибки — ObvTypes.Fail. *)

	IMPORT Strings, ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, ObvScopes, ObvO7Parse;

	CONST
		fieldFramePrefix* = "$f:";	(** ключ рамки кучи по полю (ObvSema.FieldKey): "$f:" + запись + "." + поле | "*"; "$f:$tag" — тег (NEW) *)
		reserved = " INTEGER BOOLEAN CHAR ADDRESS BYTE LEN ASSERT SET REAL ";
		builtinFunctions = " ABS ODD LSL ASR ROR ORD CHR LEN FLOOR FLT ";
		builtinProcedures = " INC DEC INCL EXCL NEW PACK UNPK ";
		cpFunctions = " LONG SHORT ASH MIN MAX ENTIER CAP BITS SIZE ";	(* --dialect cp, ADR 0012 *)
		specReserved = " and or not div mod select store len true false forall exists let ITE ";

	TYPE
		Str* = ObvStr.Str;
		Map* = ObvMap.Map;
		Builder = ObvStr.Builder;

		ConstValue* = POINTER TO RECORD
			type*: T.Prim;
			int*: LONGINT;	(** INTEGER, CHAR, маска SET, BOOLEAN (0/1) *)
			real*: REAL;
			str*: Str	(** STRING *)
		END;

		VarInfo* = POINTER TO RECORD
			name*: Str; type*: T.Type; line*, col*: INTEGER; isGlobal*: BOOLEAN;
			writable*: BOOLEAN	(** глобальная CP с экспортом * — её пишут и другие модули *)
		END;

		ProcInfo* = POINTER TO RECORD
			name*, sourceName*, parent*: Str;
			params*: A.List;	(** of T.Param *)
			ret*: T.Type;
			consts*, types*, locals*: Map;	(** ConstValue, T.Type, VarInfo *)
			body*: A.List;
			contract*: A.Contract;
			line*, col*: INTEGER;
			isModuleBody*, isImported*, opaque*, exported*, escapes*: BOOLEAN;
			modified*: Map;	(** множество имён *)
			writesMemory*, writesHeap*: BOOLEAN;
			outer*: Map;	(** VarInfo *)
			dynSpec*: BOOLEAN;	(** CP: спецификация динамически связанного метода (T_M_Contract): тела нет, вызов — по
				контракту с рамкой непривязанного метода (вся куча, свои и импортные глобальные) *)
			refines*: Str;	(** CP: переопределение метода — имя спецификации, которую оно уточняет (NIL — нет) *)
			frameSpecs*: A.Names;	(** CP: метод с телом — спецификации на пути вверх, чья рамка должна покрывать его рамку (NIL — нет) *)
			ownSpec*: BOOLEAN;	(** dynSpec этого модуля (T_M_Contract): её modifies — рамка вызова по спецификации (TASK.md 18) *)
			frame*: Map;	(** заявленная рамка (modifies): имена глобалов (импортные — M.x), "$heap", "$memory", поля кучи
				(fieldFramePrefix); NIL — не заявлена *)
			heapAll*: BOOLEAN;	(** writesHeap и место записи не сводится к полям (вызов чужого кода, p^ := ..., SYSTEM) *)
			heapFields*: Map;	(** writesHeap & ~heapAll: ключи полей кучи (fieldFramePrefix), которые пишет процедура (транзитивно) *)
			bodyOnly*: BOOLEAN;	(** зовёт только тело модуля (не экспортирована, не уходит значением, не метод): инвариант модуля
				на входе не предполагается и перед вызовом из тела не проверяется (formal-module.md, раздел 17) *)
			callsUnknown*: BOOLEAN;	(** транзитивно зовёт чужой код (процедурная переменная, метод, импорт без рамки и контракта) *)
			noCallback*: BOOLEAN;	(** заявлено nocallback (контракт; у импортной — заглушка) *)
			foreignCalls*: BOOLEAN;	(** транзитивно зовёт код, который может позвать обратно: callsUnknown или импортную процедуру
				без nocallback (любую, и с контрактом) — nocallback своей процедуры тогда FAIL (ObvVc.CheckNoCallback) *)
		END;

		SpecFunction* = POINTER TO RECORD
			name*: Str;
			params*: A.List;	(** of T.Param *)
			ret*: T.Type;
			body*: A.Expr;
			line*, col*: INTEGER;
			kind*: Str;	(** "ghost" | "helper" *)
			explicit*: BOOLEAN;
			derivedBody*: A.Expr;
			derivedLoop*: ANYPTR;
			derivedText*: Str;
			measure*: A.Expr;	(** measure: — мера завершения рекурсивного определения (10.2), NIL — нет *)
			recursive*: BOOLEAN;	(** определение вызывает само себя (define-fun-rec, проверка меры) *)
			cycle*: Map;	(** рекурсивная: имена функций её цикла (сильно связной компоненты), включая её саму; взаимная рекурсия — define-funs-rec *)
			imported*: BOOLEAN	(** из заглушки импортируемого модуля (ObvStubs): меру проверяет сам модуль, здесь — на веру *)
		END;

		RawClause* = POINTER TO RECORD keyword*, text*: Str; line*: INTEGER END;

		ErrHandler* = POINTER TO ABSTRACT RECORD END;	(** on_error(decl, exc) *)

		Pending = POINTER TO RECORD ptr: T.Pointer; target: A.NamedType END;

		Chk = RECORD
			allowed, localNames, typeNames, spec: Map;
			allowOld, allowResult, system: BOOLEAN;
			where: Str
		END;

		Carrier = POINTER TO RECORD elem: T.Type; rec: T.Record; next: Carrier END;	(* OpenCarrier *)

	VAR
		carriers: Carrier;	(* носители POINTER TO ARRAY OF E по равенству E (OpenCarrier) *)
		lenientFields*: BOOLEAN;
		selfDecl: Str;	(* ResolveTypeSection: имя объявляемого CP-типа POINTER TO RECORD *)
		recDecl: Str; recSelf: T.Record;	(* ResolveTypeSection: имя объявляемой CP-записи и сама запись (ResolveRecord):
			имя видно только в типе параметра процедурного типа её поля (EXCEPINFO.pfnDeferredFillIn) *)
		placeholders: Map;	(* ResolveTypeSection, CP: заранее объявленные указатели (владелец -> T.Pointer), ссылки вперёд *)
		cpDialect*: BOOLEAN;	(** --dialect cp (ADR 0012): типы CP — SET, CHAR, LONGINT, SHORTINT ... в SYSTEM.VAL спецификаций *)
		constVars*: A.List;	(** --dialect cp: карты имя -> VarInfo (по порядку поиска), видимые LEN(x) в константах (ADR 0012 п. 45); NIL — нет *)
		constTypes*: Map;	(** --dialect cp: типы, видимые константным выражениям (LEN/SIZE/MAX/MIN от имени типа); NIL — только основные *)

	PROCEDURE (h: ErrHandler) Handle- (name: Str; e: ObvErrors.Error), NEW, ABSTRACT;

	(* --- множества и строки ------------------------------------------- *)

	PROCEDURE NewSet* (): Map;
	BEGIN
		RETURN ObvMap.New()
	END NewSet;

	PROCEDURE Incl* (s: Map; name: Str);
	BEGIN
		s.Put(name^, NIL)
	END Incl;

	PROCEDURE InclKeys* (s, m: Map);
	(** s |= set(m) *)
		VAR i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		IF m = NIL THEN RETURN END;
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, v, x) THEN s.Put(k^, NIL) END
		END
	END InclKeys;

	PROCEDURE Keys* (m: Map): A.Names;
		VAR i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; n: A.Names;
	BEGIN
		n := A.NewNames();
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, v, x) THEN n.Add(ObvStr.New(k^)) END
		END;
		RETURN n
	END Keys;

	PROCEDURE Sort* (n: A.Names);
	(** sorted(): по кодам символов *)
		VAR i, j: INTEGER; x: Str;
	BEGIN
		FOR i := 1 TO n.len - 1 DO
			x := n.Get(i); j := i;
			WHILE (j > 0) & (n.Get(j - 1)^ > x^) DO n.Set(j, n.Get(j - 1)); DEC(j) END;
			n.Set(j, x)
		END
	END Sort;

	PROCEDURE SortedKeys* (m: Map): A.Names;
		VAR n: A.Names;
	BEGIN
		n := Keys(m); Sort(n);
		RETURN n
	END SortedKeys;

	PROCEDURE InWords (IN words, name: ARRAY OF CHAR): BOOLEAN;
		VAR b: ARRAY 64 OF CHAR; i, n: INTEGER;
	BEGIN
		n := ObvStr.Len(name);
		IF n > 60 THEN RETURN FALSE END;
		b[0] := " "; FOR i := 0 TO n - 1 DO b[i + 1] := name[i] END; b[n + 1] := " "; b[n + 2] := 0X;
		Strings.Find(words, b, 0, i);
		RETURN i >= 0
	END InWords;

	PROCEDURE Reserved* (IN name: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (name # "") & (ObvStr.Len(name) < 60) & InWords(reserved, name)
	END Reserved;

	PROCEDURE SpecReserved* (IN name: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (name # "") & InWords(specReserved, name)
	END SpecReserved;

	PROCEDURE IsFieldKey* (IN k: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (k[0] = "$") & (k[1] = "f") & (k[2] = ":")
	END IsFieldKey;

	PROCEDURE IsBuiltinFunction* (IN name: ARRAY OF CHAR; procs: Map): BOOLEAN;
	BEGIN
		IF cpDialect & (name # "") & InWords(cpFunctions, name) & ~procs.Has(name) THEN RETURN TRUE END;
		RETURN (name # "") & InWords(builtinFunctions, name) & ~procs.Has(name)
	END IsBuiltinFunction;

	PROCEDURE IsBuiltinProcedure* (IN name: ARRAY OF CHAR; procs: Map): BOOLEAN;
	BEGIN
		RETURN (name # "") & InWords(builtinProcedures, name) & ~procs.Has(name)
	END IsBuiltinProcedure;

	PROCEDURE S* (IN s: ARRAY OF CHAR): Str;
	BEGIN
		RETURN ObvStr.New(s)
	END S;

	PROCEDURE Cat* (IN a, b: ARRAY OF CHAR): Str;
		VAR x: Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Add(b);
		RETURN x.Done()
	END Cat;

	PROCEDURE Cat3* (IN a, b, c: ARRAY OF CHAR): Str;
		VAR x: Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Add(b); x.Add(c);
		RETURN x.Done()
	END Cat3;

	PROCEDURE Has* (IN s: ARRAY OF CHAR; ch: CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (s[i] # 0X) & (s[i] # ch) DO INC(i) END;
		RETURN s[i] # 0X
	END Has;

	PROCEDURE Msg* (IN a: ARRAY OF CHAR; name: Str; IN b: ARRAY OF CHAR): Builder;
	(** a + repr(name) + b *)
		VAR x: Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Repr(name^); x.Add(b);
		RETURN x
	END Msg;

	PROCEDURE ParseErr* (e: ObvErrors.Error);
	(** ошибка разборщика спецификаций как первая ошибка прохода *)
	BEGIN
		IF (e # NIL) & T.Ok() THEN T.SetErr(e) END
	END ParseErr;

	(* --- конструкторы -------------------------------------------------- *)

	PROCEDURE NewConst* (t: T.Prim; x: LONGINT): ConstValue;
		VAR c: ConstValue;
	BEGIN
		NEW(c); c.type := t; c.int := x;
		RETURN c
	END NewConst;

	PROCEDURE NewVar* (name: Str; t: T.Type; line, col: INTEGER; global: BOOLEAN): VarInfo;
		VAR v: VarInfo;
	BEGIN
		NEW(v); v.name := name; v.type := t; v.line := line; v.col := col; v.isGlobal := global;
		RETURN v
	END NewVar;

	PROCEDURE NewContract* (): A.Contract;
		VAR c: A.Contract;
	BEGIN
		NEW(c); c.requires := A.NewList(); c.ensures := A.NewList(); c.summaryEnsures := A.NewList();
		c.inferredEnsures := A.NewList(); c.decreases := A.NewList();
		RETURN c
	END NewContract;

	PROCEDURE NewProcInfo* (name: Str; line, col: INTEGER): ProcInfo;
		VAR p: ProcInfo;
	BEGIN
		NEW(p); p.name := name; p.sourceName := ObvStr.New(""); p.params := A.NewList();
		p.consts := ObvMap.New(); p.types := ObvMap.New(); p.locals := ObvMap.New(); p.body := A.NewList();
		p.contract := NewContract(); p.line := line; p.col := col; p.modified := NewSet(); p.outer := ObvMap.New();
		RETURN p
	END NewProcInfo;

	(* --- константы ----------------------------------------------------- *)

	PROCEDURE Bits (a, b: LONGINT; op: CHAR): LONGINT;
	(* побитовые операции над масками 0..2^32-1: | & ^ и a & ~b ("-") *)
		VAR r, p: LONGINT; i: INTEGER; x, y, z: BOOLEAN;
	BEGIN
		r := 0; p := 1;
		FOR i := 0 TO 31 DO
			x := ODD(a DIV p); y := ODD(b DIV p);
			CASE op OF
			| "|": z := x OR y
			| "&": z := x & y
			| "^": z := x # y
			| "-": z := x & ~y
			END;
			IF z THEN INC(r, p) END;
			p := p * 2
		END;
		RETURN r
	END Bits;

	PROCEDURE^ ConstEval* (e: A.Expr; consts: Map): ConstValue;

	PROCEDURE ConstInt* (e: A.Expr; consts: Map; IN what: ARRAY OF CHAR): LONGINT;
		VAR cv: ConstValue;
	BEGIN
		cv := ConstEval(e, consts);
		IF ~T.Ok() THEN RETURN 0 END;
		IF cv.type.kind # T.int THEN T.Fail(Cat(what, " must be an INTEGER"), e.line, e.col); RETURN 0 END;
		RETURN cv.int
	END ConstInt;

	PROCEDURE SetMask (lo, hi: LONGINT; e: A.Expr): LONGINT;
		VAR m, k, p: LONGINT;
	BEGIN
		IF ~((lo >= 0) & (lo <= T.setBits - 1) & (hi >= 0) & (hi <= T.setBits - 1)) THEN
			T.FailS("set element out of range 0..31", e.line, e.col); RETURN 0
		END;
		m := 0;
		FOR k := lo TO hi DO
			p := 1; p := ASH(p, SHORT(k)); m := Bits(m, p, "|")
		END;
		RETURN m
	END SetMask;

	PROCEDURE NewReal (x: REAL): ConstValue;
		VAR c: ConstValue;
	BEGIN
		c := NewConst(T.realT, 0); c.real := x;
		RETURN c
	END NewReal;

	PROCEDURE NewBool (b: BOOLEAN): ConstValue;
	BEGIN
		IF b THEN RETURN NewConst(T.boolT, 1) ELSE RETURN NewConst(T.boolT, 0) END
	END NewBool;

	PROCEDURE ValueEq (a, b: ConstValue): BOOLEAN;
	BEGIN
		IF a.type.kind = T.real THEN RETURN a.real = b.real
		ELSIF a.type.kind = T.string THEN RETURN a.str^ = b.str^
		ELSE RETURN a.int = b.int
		END
	END ValueEq;

	PROCEDURE ConcatStr (l, r: ConstValue): ConstValue;
		VAR b: Builder; cv: ConstValue;
	BEGIN
		b := ObvStr.NewBuilder();
		IF l.type.kind = T.char THEN b.Char(CHR(l.int)) ELSE b.AddStr(l.str) END;
		IF r.type.kind = T.char THEN b.Char(CHR(r.int)) ELSE b.AddStr(r.str) END;
		IF (b.len = 1) & (ORD(b.Done()[0]) <= T.charMax) THEN RETURN NewConst(T.charT, ORD(b.Done()[0])) END;
		cv := NewConst(T.stringT, 0); cv.str := b.Done();
		RETURN cv
	END ConcatStr;

	PROCEDURE ConstTypeName (e: A.Expr): Str;
	(* имя типа в LEN/SIZE/MAX/MIN: идентификатор (в т. ч. M.T) *)
	BEGIN
		IF e IS A.Ident THEN RETURN e(A.Ident).name END;
		IF (e IS A.Field) & (e(A.Field).base IS A.Ident) THEN RETURN Cat3(e(A.Field).base(A.Ident).name^, ".", e(A.Field).name^) END;
		RETURN NIL
	END ConstTypeName;

	PROCEDURE NamedConstType (n: Str): T.Type;
	(* тип по имени из constTypes; основные — по имени (SHORTCHAR отличается от CHAR только по имени) *)
		VAR x: ANYPTR;
	BEGIN
		IF constTypes # NIL THEN
			x := constTypes.Get(n^);
			IF (x # NIL) & (x IS T.Type) & ~(x IS T.Unsupported) THEN RETURN x(T.Type) END
		END;
		RETURN NIL
	END NamedConstType;

	PROCEDURE ConstVar (IN n: ARRAY OF CHAR): T.Type;
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		IF constVars = NIL THEN RETURN NIL END;
		FOR i := 0 TO constVars.len - 1 DO
			x := constVars.Get(i)(Map).Get(n);
			IF x # NIL THEN
				WITH x: VarInfo DO RETURN x.type | x: T.Param DO RETURN x.type | x: T.Type DO RETURN x ELSE RETURN NIL END
			END
		END;
		RETURN NIL
	END ConstVar;

	PROCEDURE ConstVarType (e: A.Expr): T.Type;
	(* --dialect cp: статический тип обозначения-переменной в LEN(x) константы (локальная, параметр, глобальная, импортная,
		их поля и элементы; ADR 0012 п. 45); NIL — не переменная *)
		VAR t: T.Type; f: T.Field;
	BEGIN
		IF ~cpDialect OR (constVars = NIL) THEN RETURN NIL END;
		WITH e: A.Ident DO RETURN ConstVar(e.name^)
		| e: A.Field DO
			t := NIL;
			IF (e.base IS A.Ident) & (ConstVar(e.base(A.Ident).name^) = NIL) THEN	(* M.x — импортная *)
				RETURN ConstVar(Cat3(e.base(A.Ident).name^, ".", e.name^)^)
			END;
			t := ConstVarType(e.base);
			IF (t # NIL) & (t IS T.Pointer) THEN t := t(T.Pointer).target END;
			IF (t # NIL) & (t IS T.Record) THEN f := t(T.Record).FieldOf(e.name^); IF f # NIL THEN RETURN f.type END END;
			RETURN NIL
		| e: A.Index DO
			t := ConstVarType(e.base);
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr # NIL) THEN t := t(T.Pointer).arr END;
			IF (t # NIL) & (t IS T.Array) THEN RETURN t(T.Array).elem END;
			RETURN NIL
		| e: A.Deref DO
			t := ConstVarType(e.base);
			IF (t # NIL) & (t IS T.Pointer) THEN IF t(T.Pointer).arr # NIL THEN RETURN t(T.Pointer).arr ELSE RETURN t(T.Pointer).target END END;
			RETURN NIL
		ELSE RETURN NIL
		END
	END ConstVarType;

	PROCEDURE PrimBounds (n: Str; OUT lo, hi: LONGINT): BOOLEAN;
	(* MIN/MAX целого, символьного типа или SET по имени; псевдоним CHAR/SHORTCHAR неоднозначен — FALSE *)
		VAR t: T.Type;
	BEGIN
		lo := 0; hi := 0;
		IF n^ = "INTEGER" THEN lo := MIN(INTEGER); hi := MAX(INTEGER)
		ELSIF n^ = "LONGINT" THEN lo := MIN(LONGINT); hi := MAX(LONGINT)
		ELSIF n^ = "SHORTINT" THEN lo := MIN(SHORTINT); hi := MAX(SHORTINT)
		ELSIF n^ = "BYTE" THEN lo := MIN(BYTE); hi := MAX(BYTE)
		ELSIF n^ = "CHAR" THEN lo := 0; hi := 0FFFFH
		ELSIF n^ = "SHORTCHAR" THEN lo := 0; hi := 0FFH
		ELSIF n^ = "SET" THEN lo := 0; hi := T.setBits - 1
		ELSE
			t := NamedConstType(n);
			IF t = T.intT THEN lo := MIN(INTEGER); hi := MAX(INTEGER)
			ELSIF t = T.longT THEN lo := MIN(LONGINT); hi := MAX(LONGINT)
			ELSIF t = T.shortT THEN lo := MIN(SHORTINT); hi := MAX(SHORTINT)
			ELSIF t = T.byteT THEN lo := MIN(BYTE); hi := MAX(BYTE)
			ELSIF t = T.setT THEN lo := 0; hi := T.setBits - 1
			ELSE RETURN FALSE
			END
		END;
		RETURN TRUE
	END PrimBounds;

	PROCEDURE SizeOf (n: Str; OUT size: LONGINT): BOOLEAN;
	(* SIZE основного типа, указателя (BlackBox 64 бита) или псевдонима целого типа; записи и массивы — FALSE *)
		VAR t: T.Type;
	BEGIN
		size := 0;
		IF (n^ = "BOOLEAN") OR (n^ = "SHORTCHAR") OR (n^ = "BYTE") THEN size := 1
		ELSIF (n^ = "CHAR") OR (n^ = "SHORTINT") THEN size := 2
		ELSIF (n^ = "INTEGER") OR (n^ = "SET") OR (n^ = "SHORTREAL") THEN size := 4
		ELSIF (n^ = "LONGINT") OR (n^ = "REAL") OR (n^ = "LONGREAL") OR (n^ = "SYSTEM.ADDRESS") OR (n^ = "ANYPTR")
			OR (n^ = "SYSTEM.PTR") THEN size := 8
		ELSE
			t := NamedConstType(n);
			IF (t = T.intT) OR (t = T.setT) THEN size := 4
			ELSIF t = T.longT THEN size := 8
			ELSIF t = T.shortT THEN size := 2
			ELSIF (t = T.byteT) OR (t = T.boolT) THEN size := 1
			ELSIF (t # NIL) & (t IS T.Pointer) THEN size := 8
			ELSE RETURN FALSE
			END
		END;
		RETURN TRUE
	END SizeOf;

	PROCEDURE SizeOfType* (n: Str; types: Map; OUT size: LONGINT): BOOLEAN;
	(** SIZE(n) для ObvVc: основные типы, указатели, псевдонимы целых; иначе FALSE (размер записи неизвестен) *)
		VAR saved: Map; ok: BOOLEAN;
	BEGIN
		saved := constTypes; constTypes := types; ok := SizeOf(n, size); constTypes := saved;
		RETURN ok
	END SizeOfType;

	PROCEDURE IntConst (x: LONGINT): ConstValue;
	BEGIN
		RETURN NewConst(T.intT, x)
	END IntConst;

	PROCEDURE CpConstCall (e: A.CallExpr; consts: Map): ConstValue;
	(* --dialect cp: MAX/MIN (тип или два значения), SIZE, LEN (тип-массив или строковая константа), SHORT, LONG,
		ENTIER, BITS в константных выражениях. NIL без ошибки — не эта функция *)
		VAR name, tn: Str; lo, hi, size: LONGINT; t: T.Type; a, b: ConstValue; bl: Builder;
	BEGIN
		name := e.callee(A.Ident).name;
		IF ((name^ = "MAX") OR (name^ = "MIN")) & (e.args.len = 1) THEN
			tn := ConstTypeName(e.args.Get(0)(A.Expr));
			IF (tn # NIL) & PrimBounds(tn, lo, hi) THEN
				IF (tn^ = "CHAR") OR (tn^ = "SHORTCHAR") THEN
					IF name^ = "MAX" THEN RETURN NewConst(T.charT, hi) ELSE RETURN NewConst(T.charT, lo) END
				END;
				IF name^ = "MAX" THEN RETURN IntConst(hi) ELSE RETURN IntConst(lo) END
			END;
			IF (tn # NIL) & ((tn^ = "REAL") OR (tn^ = "LONGREAL")) THEN
				IF name^ = "MAX" THEN RETURN NewReal(MAX(REAL)) ELSE RETURN NewReal(MIN(REAL)) END
			END;
			T.Fail(Cat(name^, " of this type is not supported in a constant expression"), e.line, e.col); RETURN NIL
		ELSIF ((name^ = "MAX") OR (name^ = "MIN")) & (e.args.len = 2) THEN
			a := ConstEval(e.args.Get(0)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			b := ConstEval(e.args.Get(1)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			IF (a.type.kind = T.real) OR (b.type.kind = T.real) THEN
				IF a.type.kind = T.int THEN a := NewReal(a.int) END;
				IF b.type.kind = T.int THEN b := NewReal(b.int) END;
				IF (a.type.kind # T.real) OR (b.type.kind # T.real) THEN T.FailS("MAX/MIN needs numbers", e.line, e.col); RETURN NIL END;
				IF (name^ = "MAX") = (a.real >= b.real) THEN RETURN a ELSE RETURN b END
			END;
			IF (a.type.kind # b.type.kind) OR ~((a.type.kind = T.int) OR (a.type.kind = T.char)) THEN
				T.FailS("MAX/MIN needs two INTEGER or CHAR constants", e.line, e.col); RETURN NIL
			END;
			IF (name^ = "MAX") = (a.int >= b.int) THEN RETURN a ELSE RETURN b END
		ELSIF (name^ = "SIZE") & (e.args.len = 1) THEN
			tn := ConstTypeName(e.args.Get(0)(A.Expr));
			IF (tn # NIL) & SizeOf(tn, size) THEN RETURN IntConst(size) END;
			T.FailS("SIZE of this type is not supported in a constant expression", e.line, e.col); RETURN NIL
		ELSIF (name^ = "LEN") & (e.args.len = 1) THEN
			t := ConstVarType(e.args.Get(0)(A.Expr));
			IF t # NIL THEN
				IF (t IS T.Array) & ~t(T.Array).open & (t(T.Array).length >= 0) THEN RETURN IntConst(t(T.Array).length) END;
				T.FailS("LEN of this operand is not supported in a constant expression", e.line, e.col); RETURN NIL
			END;
			tn := ConstTypeName(e.args.Get(0)(A.Expr));
			IF (tn # NIL) & ~consts.Has(tn^) THEN
				t := NamedConstType(tn);
				IF (t # NIL) & (t IS T.Array) & ~t(T.Array).open & (t(T.Array).length >= 0) THEN RETURN IntConst(t(T.Array).length) END;
				T.FailS("LEN of this operand is not supported in a constant expression", e.line, e.col); RETURN NIL
			END;
			a := ConstEval(e.args.Get(0)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			IF a.type.kind = T.string THEN RETURN IntConst(ObvStr.Len(a.str^)) END;	(* LEN("abc") = 3 в BlackBox *)
			IF a.type.kind = T.char THEN RETURN IntConst(1) END;
			T.FailS("LEN of this operand is not supported in a constant expression", e.line, e.col); RETURN NIL
		ELSIF (name^ = "ASH") & (e.args.len = 2) THEN	(* ASH(x, n) = x * 2^n (n < 0 — ENTIER(x / 2^-n)) *)
			a := ConstEval(e.args.Get(0)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			b := ConstEval(e.args.Get(1)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			IF (a.type.kind # T.int) OR (b.type.kind # T.int) THEN T.FailS("ASH needs two integer constants", e.line, e.col); RETURN NIL END;
			IF (b.int >= 0) & (b.int <= 62) & (ABS(a.int) < ASH(1L, 62 - SHORT(b.int))) THEN RETURN IntConst(ASH(a.int, SHORT(b.int))) END;
			IF (b.int < 0) & (b.int >= -63) THEN RETURN IntConst(ASH(a.int, SHORT(b.int))) END;
			T.FailS("ASH constant out of range", e.line, e.col); RETURN NIL
		ELSIF ((name^ = "SHORT") OR (name^ = "LONG") OR (name^ = "ENTIER") OR (name^ = "BITS")) & (e.args.len = 1) THEN
			a := ConstEval(e.args.Get(0)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
			IF name^ = "ENTIER" THEN
				IF a.type.kind # T.real THEN T.FailS("ENTIER needs a REAL", e.line, e.col); RETURN NIL END;
				IF (a.real >= 9.2E18) OR (a.real <= -9.2E18) THEN T.FailS("ENTIER constant out of range", e.line, e.col); RETURN NIL END;
				RETURN IntConst(ENTIER(a.real))
			ELSIF name^ = "BITS" THEN
				IF a.type.kind # T.int THEN T.FailS("BITS needs an INTEGER", e.line, e.col); RETURN NIL END;
				RETURN NewConst(T.setT, a.int MOD 100000000L)
			ELSIF name^ = "LONG" THEN
				IF ~((a.type.kind = T.int) OR (a.type.kind = T.char) OR (a.type.kind = T.real)) THEN T.FailS("LONG needs a number", e.line, e.col); RETURN NIL END;
				RETURN a
			END;
			(* SHORT: константа, что не помещается, — ошибка компиляции BlackBox; REAL -> SHORTREAL меняет значение *)
			IF (a.type.kind = T.int) & (a.int >= MIN(INTEGER)) & (a.int <= MAX(INTEGER)) THEN RETURN a END;
			IF (a.type.kind = T.char) & (a.int <= 0FFH) THEN RETURN a END;
			IF (a.type.kind = T.real) & (ABS(a.real) <= MAX(SHORTREAL)) THEN RETURN NewReal(SHORT(a.real)) END;	(* округление как в BlackBox *)
			bl := ObvStr.NewBuilder(); bl.Add("SHORT of this constant is not supported");
			T.FailB(bl, e.line, e.col); RETURN NIL
		END;
		RETURN NIL
	END CpConstCall;

	PROCEDURE ConstEval* (e: A.Expr; consts: Map): ConstValue;
		VAR cv, l, r, arg: ConstValue; i, res: INTEGER; lo, hi, m, a, b: LONGINT; se: A.SetElem; x: REAL;
			op: Str; name: Str; bl: Builder; v: ANYPTR; lt: BOOLEAN;
	BEGIN
		WITH e: A.IntLit DO RETURN NewConst(T.intT, e.value)
		| e: A.RealLit DO Strings.StringToReal(e.text^, x, res); RETURN NewReal(x)
		| e: A.SetLit DO
			m := 0;
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem);
				lo := ConstInt(se.first, consts, "set element"); IF ~T.Ok() THEN RETURN NIL END;
				IF se.last = NIL THEN hi := lo ELSE hi := ConstInt(se.last, consts, "set element") END;
				IF ~T.Ok() THEN RETURN NIL END;
				m := Bits(m, SetMask(lo, hi, se.first), "|"); IF ~T.Ok() THEN RETURN NIL END
			END;
			RETURN NewConst(T.setT, m)
		| e: A.CharLit DO RETURN NewConst(T.charT, e.value)
		| e: A.StrLit DO
			IF (ObvStr.Len(e.value^) = 1) & (ORD(e.value[0]) <= T.charMax) THEN RETURN NewConst(T.charT, ORD(e.value[0])) END;
			cv := NewConst(T.stringT, 0); cv.str := e.value; RETURN cv
		| e: A.BoolLit DO RETURN NewBool(e.value)
		| e: A.Ident DO
			v := consts.Get(e.name^);
			IF consts.Has(e.name^) & (v # NIL) THEN RETURN v(ConstValue) END;
			T.FailB(Msg("unknown constant ", e.name, ""), e.line, e.col); RETURN NIL
		| e: A.UnOp DO
			cv := ConstEval(e.operand, consts); IF ~T.Ok() THEN RETURN NIL END;
			IF e.op^ = "-" THEN
				IF cv.type.kind = T.real THEN RETURN NewReal(-cv.real) END;
				IF cv.type.kind = T.set THEN RETURN NewConst(T.setT, 0FFFFFFFFL - cv.int) END;
				IF cv.type.kind # T.int THEN T.FailS("unary '-' requires an INTEGER operand", e.line, e.col); RETURN NIL END;
				RETURN NewConst(T.intT, -cv.int)
			ELSIF e.op^ = "~" THEN
				IF cv.type.kind # T.bool THEN T.FailS("unary '~' requires a BOOLEAN operand", e.line, e.col); RETURN NIL END;
				RETURN NewBool(cv.int = 0)
			END;
			T.FailB(Msg("unsupported unary operator ", e.op, " in constant expression"), e.line, e.col); RETURN NIL
		| e: A.BinOp DO
			l := ConstEval(e.left, consts); IF ~T.Ok() THEN RETURN NIL END;
			r := ConstEval(e.right, consts); IF ~T.Ok() THEN RETURN NIL END;
			op := e.op;
			IF cpDialect & (op^ = "+") & ((l.type.kind = T.char) OR (l.type.kind = T.string)) & ((r.type.kind = T.char) OR (r.type.kind = T.string)) THEN
				RETURN ConcatStr(l, r)	(* CP: "a" + 0DX — конкатенация строковых констант *)
			END;
			IF cpDialect & ((op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "/")) THEN
				(* CP: смешанная арифметика REAL и целых, "/" над целыми — REAL *)
				IF (l.type.kind = T.int) & ((r.type.kind = T.real) OR (op^ = "/") & (r.type.kind = T.int)) THEN l := NewReal(l.int) END;
				IF (r.type.kind = T.int) & (l.type.kind = T.real) THEN r := NewReal(r.int) END
			END;
			IF ((op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "/")) & (l.type.kind = T.set) & (r.type.kind = T.set) THEN
				IF op^ = "+" THEN m := Bits(l.int, r.int, "|")
				ELSIF op^ = "-" THEN m := Bits(l.int, r.int, "-")
				ELSIF op^ = "*" THEN m := Bits(l.int, r.int, "&")
				ELSE m := Bits(l.int, r.int, "^")
				END;
				RETURN NewConst(T.setT, m)
			END;
			IF ((op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "/")) & (l.type.kind = T.real) & (r.type.kind = T.real) THEN
				IF (op^ = "/") & (r.real = 0.0) THEN T.FailS("REAL constant division by zero", e.line, e.col); RETURN NIL END;
				IF op^ = "+" THEN x := l.real + r.real
				ELSIF op^ = "-" THEN x := l.real - r.real
				ELSIF op^ = "*" THEN x := l.real * r.real
				ELSE x := l.real / r.real
				END;
				RETURN NewReal(x)
			END;
			IF (op^ = "IN") & (l.type.kind = T.int) & (r.type.kind = T.set) THEN
				IF (l.int < 0) OR (l.int >= T.setBits) THEN T.FailS("set element out of range", e.line, e.col); RETURN NIL END;
				RETURN NewBool(ODD(ASH(r.int, -SHORT(l.int))))
			END;
			IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
				IF (l.type.kind # T.int) OR (r.type.kind # T.int) THEN
					T.FailB(Msg("operator ", op, " requires INTEGER operands"), e.line, e.col); RETURN NIL
				END;
				a := l.int; b := r.int;
				IF op^ = "+" THEN RETURN NewConst(T.intT, a + b)
				ELSIF op^ = "-" THEN RETURN NewConst(T.intT, a - b)
				ELSIF op^ = "*" THEN RETURN NewConst(T.intT, a * b)
				END;
				IF b <= 0 THEN
					bl := ObvStr.NewBuilder(); bl.AddStr(op); bl.Add(" with non-positive constant divisor "); bl.Int(b);
					T.FailB(bl, e.line, e.col); RETURN NIL
				END;
				IF op^ = "DIV" THEN RETURN NewConst(T.intT, a DIV b) END;
				RETURN NewConst(T.intT, a MOD b)
			END;
			IF (op^ = "=") OR (op^ = "#") THEN
				IF l.type.kind # r.type.kind THEN
					bl := ObvStr.NewBuilder(); bl.Add("cannot compare "); bl.AddStr(l.type.name); bl.Add(" and ");
					bl.AddStr(r.type.name); T.FailB(bl, e.line, e.col); RETURN NIL
				END;
				RETURN NewBool(ValueEq(l, r) = (op^ = "="))
			END;
			IF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
				IF (l.type.kind # r.type.kind) OR ~((l.type.kind = T.int) OR (l.type.kind = T.char) OR (l.type.kind = T.real)) THEN
					T.FailB(Msg("operator ", op, " requires INTEGER or CHAR operands"), e.line, e.col); RETURN NIL
				END;
				IF l.type.kind = T.real THEN
					IF op^ = "<" THEN lt := l.real < r.real ELSIF op^ = "<=" THEN lt := l.real <= r.real
					ELSIF op^ = ">" THEN lt := l.real > r.real ELSE lt := l.real >= r.real
					END
				ELSE
					IF op^ = "<" THEN lt := l.int < r.int ELSIF op^ = "<=" THEN lt := l.int <= r.int
					ELSIF op^ = ">" THEN lt := l.int > r.int ELSE lt := l.int >= r.int
					END
				END;
				RETURN NewBool(lt)
			END;
			IF (op^ = "&") OR (op^ = "|") OR (op^ = "OR") THEN
				IF (l.type.kind # T.bool) OR (r.type.kind # T.bool) THEN
					T.FailB(Msg("operator ", op, " requires BOOLEAN operands"), e.line, e.col); RETURN NIL
				END;
				IF op^ = "&" THEN RETURN NewBool((l.int # 0) & (r.int # 0)) END;
				RETURN NewBool((l.int # 0) OR (r.int # 0))
			END;
			T.FailB(Msg("operator ", op, " is not allowed in a constant expression"), e.line, e.col); RETURN NIL
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & (e.args.len = 1) & InWords(" ORD CHR ABS ODD FLT FLOOR ", e.callee(A.Ident).name^) THEN
				arg := ConstEval(e.args.Get(0)(A.Expr), consts); IF ~T.Ok() THEN RETURN NIL END;
				name := e.callee(A.Ident).name;
				IF name^ = "ORD" THEN
					IF arg.type.kind = T.bool THEN RETURN NewConst(T.intT, arg.int) END;
					IF arg.type.kind = T.set THEN
						IF arg.int >= 80000000L THEN RETURN NewConst(T.intT, arg.int - 100000000L) END;
						RETURN NewConst(T.intT, arg.int)
					END;
					RETURN NewConst(T.intT, arg.int)
				END;
				IF (name^ = "FLT") & (arg.type.kind = T.int) THEN RETURN NewReal(arg.int) END;
				IF (name^ = "FLOOR") & (arg.type.kind = T.real) THEN RETURN NewConst(T.intT, ENTIER(arg.real)) END;
				IF (name^ = "ABS") & (arg.type.kind = T.real) THEN RETURN NewReal(ABS(arg.real)) END;
				IF arg.type.kind # T.int THEN T.Fail(Cat(name^, " requires an INTEGER argument"), e.line, e.col); RETURN NIL END;
				IF name^ = "CHR" THEN
					IF (arg.int < 0) OR (arg.int > T.charMax) THEN
						bl := ObvStr.NewBuilder(); bl.Add("CHR argument "); bl.Int(arg.int); bl.Add(" is out of range 0.."); bl.Int(T.charMax);
						T.FailB(bl, e.line, e.col); RETURN NIL
					END;
					RETURN NewConst(T.charT, arg.int)
				END;
				IF name^ = "ABS" THEN RETURN NewConst(T.intT, ABS(arg.int)) END;
				RETURN NewBool(ODD(arg.int))
			END;
			IF cpDialect & (e.callee IS A.Ident) THEN cv := CpConstCall(e, consts); IF (cv # NIL) OR ~T.Ok() THEN RETURN cv END END;
			T.FailS("function calls are not allowed in constant expressions", e.line, e.col); RETURN NIL
		ELSE
			T.FailS("this expression is not a constant expression", e.line, e.col); RETURN NIL
		END
	END ConstEval;

	(* --- типы ---------------------------------------------------------- *)

	PROCEDURE^ ResolveTypeExpr* (t: A.TypeExpr; types, consts: Map; allowOpen: BOOLEAN; owner: Str; pending: A.List): T.Type;

	PROCEDURE PosStr (b: Builder; line, col: INTEGER);
	BEGIN
		b.Int(line); b.Char(":"); b.Int(col)
	END PosStr;

	PROCEDURE SizeInExpr (e: A.Expr): BOOLEAN;
	(* в выражении есть вызов SIZE(…) *)
		VAR i: INTEGER;
	BEGIN
		WITH e: A.CallExpr DO
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "SIZE") THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF SizeInExpr(e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN SizeInExpr(e.left) OR SizeInExpr(e.right)
		| e: A.UnOp DO RETURN SizeInExpr(e.operand)
		ELSE RETURN FALSE
		END
	END SizeInExpr;

	PROCEDURE ResolveArray (t: A.ArrayType; types, consts: Map; allowOpen: BOOLEAN; owner: Str; pending: A.List): T.Type;
		VAR inner, outer: A.ArrayType; i: INTEGER; x: ANYPTR; open: BOOLEAN; len: LONGINT; elem: T.Type; le: A.Expr; saved: Map;
	BEGIN
		IF t.lengths.len > 1 THEN
			NEW(inner); inner.lengths := A.NewList(); inner.elem := t.elem; inner.line := t.line; inner.col := t.col;
			FOR i := 1 TO t.lengths.len - 1 DO inner.lengths.Add(t.lengths.Get(i)) END;
			NEW(outer); outer.lengths := A.NewList(); outer.lengths.Add(t.lengths.Get(0)); outer.elem := inner;
			outer.line := t.line; outer.col := t.col;
			RETURN ResolveTypeExpr(outer, types, consts, allowOpen, owner, pending)
		END;
		x := t.lengths.Get(0); len := 0;
		IF x = NIL THEN
			IF ~allowOpen THEN T.FailS("open arrays are only allowed as formal parameter types", t.line, t.col); RETURN NIL END;
			open := TRUE
		ELSE
			le := x(A.Expr); open := FALSE;
			saved := constTypes; constTypes := types;
			len := ConstInt(le, consts, "array length"); constTypes := saved;
			IF ~T.Ok() & cpDialect & SizeInExpr(le) THEN
				(* CP: SIZE записи в длине (ARRAY SIZE(A.CONTEXT)+15 OF BYTE): раскладка записей не моделируется — длина
					неизвестна (-1). Тип принимается; значение такого массива ObvVc не строит (ArrLen): процедура, что
					его касается, пропускается (ADR 0012 п. 56) *)
				T.Reset(); len := -1
			ELSIF ~T.Ok() THEN RETURN NIL
			END;
			IF (len < 0) & (len # -1) OR (len = -1) & ~cpDialect THEN T.FailS("array length must be non-negative", le.line, le.col); RETURN NIL END
		END;
		elem := ResolveTypeExpr(t.elem, types, consts, allowOpen & open, owner, pending); IF ~T.Ok() THEN RETURN NIL END;
		(* CP: ARRAY OF ARRAY OF T — тип допустим (параметр, POINTER TO); значения такого типа ObvVc не строит
			(ObvVc.NewArr — ошибка, процедура пропускается: ADR 0012 п. 42) *)
		IF (elem IS T.Array) & elem(T.Array).open & ~cpDialect THEN
			T.FailS("open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported", t.elem.line, t.elem.col);
			RETURN NIL
		END;
		IF ~((elem IS T.Prim) OR (elem IS T.Pointer) OR (elem IS T.Array) OR (elem IS T.Record) OR cpDialect & (elem IS T.Proc)) THEN
			T.FailS("arrays of this element type are not supported", t.elem.line, t.elem.col); RETURN NIL
		END;
		RETURN T.NewArray(open, len, elem)
	END ResolveArray;

	PROCEDURE EqualElem (a, b: T.Type): BOOLEAN;
	(* CP, «равные типы» (Appendix A) элементов открытых массивов: тот же тип; основные типы одного имени; указатели
		с той же базой (запись или носитель POINTER TO ARRAY, общий для равных); открытые массивы равных элементов *)
	BEGIN
		IF a = b THEN RETURN TRUE END;
		IF (a = NIL) OR (b = NIL) THEN RETURN FALSE END;
		IF (a IS T.Prim) & (b IS T.Prim) THEN RETURN (a.kind = b.kind) & (a.name # NIL) & (b.name # NIL) & (a.name^ = b.name^) END;
		IF (a IS T.Pointer) & (b IS T.Pointer) THEN
			RETURN (a(T.Pointer).target # NIL) & (a(T.Pointer).target = b(T.Pointer).target)
		END;
		IF (a IS T.Array) & (b IS T.Array) THEN
			RETURN a(T.Array).open & b(T.Array).open & EqualElem(a(T.Array).elem, b(T.Array).elem)
		END;
		RETURN FALSE
	END EqualElem;

	PROCEDURE OpenCarrier (at: T.Array; n: Str): T.Record;
	(* POINTER TO ARRAY OF E: все такие типы с равными E — равные типы CP (Appendix A, п. 2 и 4), значения
		присваиваются и передаются друг другу; носитель (а с ним и карта кучи $len/$data) у них общий *)
		VAR c: Carrier; r: T.Record;
	BEGIN
		c := carriers; WHILE (c # NIL) & ~EqualElem(c.elem, at.elem) DO c := c.next END;
		IF c # NIL THEN RETURN c.rec END;
		r := T.NewRecord(n, NIL);	(* имя — по первому такому типу *)
		r.fields.Add(T.NewField(S(T.lenField), T.intT));
		r.fields.Add(T.NewField(S(T.dataField), at));
		NEW(c); c.elem := at.elem; c.rec := r; c.next := carriers; carriers := c;
		RETURN r
	END OpenCarrier;

	PROCEDURE ResetCarriers*;
	(** новый анализ модуля (ObvSema.Analyze): носители прежних прогонов не переходят в новый *)
	BEGIN
		carriers := NIL
	END ResetCarriers;

	PROCEDURE ArrayPointer (ptr: T.Pointer; t: A.PointerType; types, consts: Map; n: Str; pending: A.List): T.Type;
	(* --dialect cp: POINTER TO ARRAY [n] OF E — указатель на запись-носитель {$len: INTEGER; $data: ARRAY OF E}
		(ObvVc: p^ — $data длины $len, NEW(p, n) — $len := n) *)
		VAR at: T.Type; r: T.Record; b: Builder;
	BEGIN
		at := ResolveTypeExpr(t.target, types, consts, TRUE, n, pending); IF ~T.Ok() THEN RETURN NIL END;
		(* элемент — базовый тип, указатель, запись (столбцы по полям, как массив записей) или массив
			фиксированной длины; открытые внутренние измерения (NEW(p, n, m)) не поддержаны *)
		IF ~(at IS T.Array) OR (at(T.Array).elem IS T.Array) & at(T.Array).elem(T.Array).open & ~cpDialect THEN
			T.FailS("POINTER TO ARRAY: open inner dimensions (POINTER TO ARRAY OF ARRAY OF T) are not supported", t.line, t.col);
			RETURN NIL
		END;
		IF (n = NIL) OR (n^ = "") THEN b := ObvStr.NewBuilder(); b.Add("<array at "); PosStr(b, t.line, t.col); b.Char(">"); n := b.Done() END;
		IF cpDialect & at(T.Array).open THEN ptr.target := OpenCarrier(at(T.Array), n); ptr.arr := at(T.Array); RETURN ptr END;
		r := T.NewRecord(n, NIL);
		r.fields.Add(T.NewField(S(T.lenField), T.intT));
		r.fields.Add(T.NewField(S(T.dataField), at));
		ptr.target := r; ptr.arr := at(T.Array);
		RETURN ptr
	END ArrayPointer;

	PROCEDURE ResolveRecord (t: A.RecordType; types, consts: Map; owner: Str; pending: A.List): T.Type;
		VAR baseT: T.Record; base: ANYPTR; name: Str; b: Builder; seen: Map; i: INTEGER; fd: A.FieldDecl;
			ft: T.Type; saved: ObvErrors.Error; f: T.Field; r: T.Record;
	BEGIN
		baseT := NIL;
		IF t.base # NIL THEN
			base := types.Get(t.base^);
			IF base = NIL THEN T.FailB(Msg("unknown base type ", t.base, ""), t.line, t.col); RETURN NIL END;
			IF (base IS T.Pointer) & (base(T.Pointer).target # NIL) THEN base := base(T.Pointer).target END;
			IF ~(base IS T.Record) THEN T.FailB(Msg("base type ", t.base, " is not a record type"), t.line, t.col); RETURN NIL END;
			baseT := base(T.Record)
		END;
		IF (owner # NIL) & (owner^ # "") THEN name := owner
		ELSE b := ObvStr.NewBuilder(); b.Add("<anonymous record at "); PosStr(b, t.line, t.col); b.Char(">"); name := b.Done()
		END;
		r := T.NewRecord(name, baseT); seen := NewSet();
		IF (recDecl # NIL) & (recSelf = NIL) THEN recSelf := r END;
		FOR i := 0 TO t.fields.len - 1 DO
			fd := t.fields.Get(i)(A.FieldDecl);
			IF seen.Has(fd.name^) THEN T.FailB(Msg("duplicate record field ", fd.name, ""), fd.line, fd.col); RETURN NIL END;
			IF baseT # NIL THEN
				f := baseT.FieldOf(fd.name^); IF ~T.Ok() THEN RETURN NIL END;
				IF f # NIL THEN
					b := Msg("field ", fd.name, " is already inherited from "); b.AddStr(baseT.name);
					T.FailB(b, fd.line, fd.col); RETURN NIL
				END
			END;
			Incl(seen, fd.name);
			ft := ResolveTypeExpr(fd.type, types, consts, FALSE, Cat3(name^, ".", fd.name^), pending);
			IF ~T.Ok() THEN
				IF ~lenientFields THEN RETURN NIL END;
				saved := T.err; T.Reset();
				ft := T.NewUnsupported(Cat3(name^, ".", fd.name^), saved.msg)
			END;
			IF (ft IS T.Array) & ft(T.Array).open THEN T.FailS("record fields cannot be open arrays", fd.line, fd.col); RETURN NIL END;
			r.fields.Add(T.NewField(fd.name, ft))
		END;
		RETURN r
	END ResolveRecord;

	PROCEDURE Opaque (ptr: T.Pointer; n: Str; line, col: INTEGER): T.Pointer;
	(* --dialect cp, заглушки импорта (lenientFields): указатель, чью базу не выразить (массив записей, многомерный,
		указатель на указатель, неразрешимое имя), — непрозрачный: база — запись без полей. Его можно передавать,
		сравнивать, хранить; разыменование и индекс — ошибка семантики там, где его используют (честно) *)
		VAR b: Builder;
	BEGIN
		IF (n = NIL) OR (n^ = "") THEN b := ObvStr.NewBuilder(); b.Add("<opaque at "); PosStr(b, line, col); b.Char(">"); n := b.Done() END;
		ptr.target := T.NewRecord(n, NIL); ptr.arr := NIL;
		RETURN ptr
	END Opaque;

	PROCEDURE ResolveTypeExpr* (t: A.TypeExpr; types, consts: Map; allowOpen: BOOLEAN; owner: Str; pending: A.List): T.Type;
		VAR found, x: ANYPTR; n: Str; params: A.List; seen: Map; i: INTEGER; prm: A.Param; pt, ret, res: T.Type;
			b: Builder; ptr: T.Pointer; pd: Pending; tn: A.NamedType;
	BEGIN
		IF owner = NIL THEN owner := S("") END;
		WITH t: A.NamedType DO
			n := t.name; found := types.Get(n^);
			IF found # NIL THEN
				IF found IS T.Unsupported THEN
					b := ObvStr.NewBuilder(); b.Add("type "); b.AddStr(n); b.Add(" is not supported: ");
					b.AddStr(found(T.Unsupported).reason); T.FailB(b, t.line, t.col); RETURN NIL
				END;
				IF ~allowOpen & (found IS T.Array) & found(T.Array).open THEN	(* CP: Bytes = ARRAY OF BYTE (п. 37) *)
					T.FailS("open arrays are only allowed as formal parameter types", t.line, t.col); RETURN NIL
				END;
				RETURN found(T.Type)
			END;
			IF n^ = "INTEGER" THEN RETURN T.intT
			ELSIF n^ = "BOOLEAN" THEN RETURN T.boolT
			ELSIF n^ = "CHAR" THEN RETURN T.charT
			ELSIF n^ = "SET" THEN RETURN T.setT
			ELSIF (n^ = "REAL") OR (n^ = "LONGREAL") THEN RETURN T.realT
			ELSIF cpDialect & (n^ = "LONGINT") THEN RETURN T.longT
			ELSIF cpDialect & (n^ = "SHORTINT") THEN RETURN T.shortT
			ELSIF cpDialect & (n^ = "BYTE") THEN RETURN T.byteT
			ELSIF cpDialect & (n^ = "SHORTCHAR") THEN RETURN T.charT
			ELSIF cpDialect & (n^ = "SHORTREAL") THEN RETURN T.realT
			ELSIF cpDialect & ((n^ = "ANYPTR") OR (n^ = "SYSTEM.PTR")) THEN RETURN T.anyPtrT	(* SYSTEM.PTR: строже, чем есть (присваивание без охраны — ошибка) *)
			ELSIF cpDialect & (n^ = "ANYREC") THEN RETURN T.anyRecT
			ELSIF cpDialect & (n^ = "SYSTEM.ADDRESS") THEN RETURN T.longT	(* BlackBox 64 бита (.work/bb): ADDRESS = LONGINT *)
			ELSIF (n^ = "LONGINT") OR (n^ = "ADDRESS") OR (n^ = "BYTE") THEN RETURN T.intT
			END;
			T.FailB(Msg("unknown type ", n, ""), t.line, t.col); RETURN NIL
		| t: A.ProcType DO
			params := A.NewList(); seen := NewSet();
			FOR i := 0 TO t.params.len - 1 DO
				prm := t.params.Get(i)(A.Param);
				IF seen.Has(prm.name^) THEN T.FailB(Msg("duplicate formal parameter ", prm.name, ""), prm.line, prm.col); RETURN NIL END;
				Incl(seen, prm.name);
				IF (recSelf # NIL) & (prm.type IS A.NamedType) & (prm.type(A.NamedType).name^ = recDecl^) & ~types.Has(recDecl^) THEN
					pt := recSelf	(* CP: запись в типе параметра процедурного типа своего поля (по ссылке, размер не нужен) *)
				ELSE pt := ResolveTypeExpr(prm.type, types, consts, TRUE, Cat3(owner^, ".", prm.name^), pending)
				END;
				IF ~T.Ok() THEN RETURN NIL END;
				IF pt IS T.Unsupported THEN
					b := ObvStr.NewBuilder(); b.Add("unsupported parameter type: "); b.AddStr(pt(T.Unsupported).reason);
					T.FailB(b, prm.line, prm.col); RETURN NIL
				END;
				params.Add(T.NewParam(prm.name, pt, prm.byVar, prm.line, prm.col)); params.Get(params.len - 1)(T.Param).inMode := prm.inMode
			END;
			ret := NIL;
			IF t.returnType # NIL THEN
				ret := ResolveTypeExpr(t.returnType, types, consts, FALSE, Cat(owner^, ".result"), pending);
				IF ~T.Ok() THEN RETURN NIL END
			END;
			IF (owner^ # "") & ~Has(owner^, ".") & ~Has(owner^, " ") THEN n := owner ELSE n := S("PROCEDURE") END;
			RETURN T.NewProc(n, params, ret)
		| t: A.ArrayType DO RETURN ResolveArray(t, types, consts, allowOpen, owner, pending)
		| t: A.RecordType DO RETURN ResolveRecord(t, types, consts, owner, pending)
		| t: A.PointerType DO
			x := NIL; IF (placeholders # NIL) & (owner^ # "") THEN x := placeholders.Get(owner^) END;
			IF x # NIL THEN ptr := x(T.Pointer); IF placeholders.Delete(owner^) THEN END
			ELSIF owner^ # "" THEN ptr := T.NewPointer(owner)
			ELSE b := ObvStr.NewBuilder(); b.Add("POINTER at "); PosStr(b, t.line, t.col); ptr := T.NewPointer(b.Done())
			END;
			IF (t.target IS A.NamedType) & ~types.Has(t.target(A.NamedType).name^) THEN
				tn := t.target(A.NamedType);
				IF pending = NIL THEN T.FailB(Msg("unknown pointer base type ", tn.name, ""), tn.line, tn.col); RETURN NIL END;
				NEW(pd); pd.ptr := ptr; pd.target := tn; pending.Add(pd);
				RETURN ptr
			END;
			IF selfDecl # NIL THEN types.Put(selfDecl^, ptr); selfDecl := NIL END;
			IF owner^ # "" THEN n := Cat(owner^, "^") ELSE n := S("") END;
			IF cpDialect & ((t.target IS A.ArrayType)
				OR (t.target IS A.NamedType) & (types.Get(t.target(A.NamedType).name^) # NIL) & (types.Get(t.target(A.NamedType).name^) IS T.Array)) THEN
				res := ArrayPointer(ptr, t, types, consts, n, pending);
				IF ~T.Ok() & cpDialect & lenientFields THEN T.Reset(); RETURN Opaque(ptr, n, t.line, t.col) END;
				RETURN res
			END;
			res := ResolveTypeExpr(t.target, types, consts, FALSE, n, pending);
			IF cpDialect & lenientFields & (~T.Ok() OR ~(res IS T.Record)) THEN T.Reset(); RETURN Opaque(ptr, n, t.line, t.col) END;
			IF ~T.Ok() THEN RETURN NIL END;
			IF res IS T.Pointer THEN T.FailS("pointer to pointer is not Oberon-07", t.line, t.col); RETURN NIL END;
			IF ~(res IS T.Record) THEN
				T.FailS("only pointers to records are supported (Oberon-07 pointer base types are records)", t.line, t.col);
				RETURN NIL
			END;
			ptr.target := res(T.Record);
			RETURN ptr
		ELSE
			T.FailS("unsupported type expression", t.line, t.col); RETURN NIL
		END
	END ResolveTypeExpr;

	PROCEDURE ResolvePending (pd: Pending; types: Map);
		VAR r: ANYPTR;
	BEGIN
		r := types.Get(pd.target.name^);
		IF cpDialect & lenientFields & ((r = NIL) OR (r IS T.Pointer) OR ~(r IS T.Record)) THEN
			pd.ptr.target := T.NewRecord(Cat(pd.ptr.name^, "^"), NIL); RETURN	(* непрозрачный, см. Opaque *)
		END;
		IF r = NIL THEN T.FailB(Msg("unknown pointer base type ", pd.target.name, ""), pd.target.line, pd.target.col); RETURN END;
		IF (r IS T.Pointer) OR ~(r IS T.Record) THEN
			T.FailS("only pointers to records are supported (Oberon-07 pointer base types are records)", pd.target.line, pd.target.col);
			RETURN
		END;
		pd.ptr.target := r(T.Record)
	END ResolvePending;

	PROCEDURE TypeDeps (t: A.TypeExpr; out: A.Names);
	(* имена, от которых зависит разрешение t (кроме целей указателей — те откладываются, Pending) *)
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		IF t = NIL THEN RETURN END;
		WITH t: A.NamedType DO out.Add(t.name)
		| t: A.ArrayType DO TypeDeps(t.elem, out)
		| t: A.RecordType DO
			IF t.base # NIL THEN out.Add(t.base) END;
			FOR i := 0 TO t.fields.len - 1 DO TypeDeps(t.fields.Get(i)(A.FieldDecl).type, out) END
		| t: A.PointerType DO	(* POINTER TO RECORD … END: поля разрешаются сразу; цель-имя — отложенно *)
			IF ~(t.target IS A.NamedType) THEN TypeDeps(t.target, out) END
		| t: A.ProcType DO
			FOR i := 0 TO t.params.len - 1 DO
				x := t.params.Get(i); IF x IS A.Param THEN TypeDeps(x(A.Param).type, out) END
			END;
			TypeDeps(t.returnType, out)
		ELSE
		END
	END TypeDeps;

	PROCEDURE DepOrder (decls: A.List): A.List;
	(* CP: тип можно использовать до его объявления в том же разделе TYPE (stat_t с полем timespec_t ниже):
		объявления в порядке зависимостей (поиск в глубину; цикл — исходный порядок) *)
		VAR out: A.List; state: POINTER TO ARRAY OF INTEGER; names: A.Names; i: INTEGER;

		PROCEDURE Visit (i: INTEGER);
			VAR deps: A.Names; j, k: INTEGER;
		BEGIN
			IF state[i] # 0 THEN RETURN END;
			state[i] := 1;
			deps := A.NewNames(); TypeDeps(decls.Get(i)(A.TypeDecl).type, deps);
			FOR j := 0 TO deps.len - 1 DO
				k := names.Index(deps.Get(j)^);
				(* имя указателя этого раздела уже есть (заготовка pre) — не зависимость *)
				IF (k >= 0) & (k # i) & ~(decls.Get(k)(A.TypeDecl).type IS A.PointerType) THEN Visit(k) END
			END;
			state[i] := 2; out.Add(decls.Get(i))
		END Visit;

	BEGIN
		out := A.NewList(); NEW(state, decls.len + 1); names := A.NewNames();
		FOR i := 0 TO decls.len - 1 DO names.Add(decls.Get(i)(A.TypeDecl).name) END;
		FOR i := 0 TO decls.len - 1 DO Visit(i) END;
		RETURN out
	END DepOrder;

	PROCEDURE ResolveTypeSection* (decls: A.List; types, consts: Map; IN prefix: ARRAY OF CHAR; onError: ErrHandler);
		VAR pending, unresolved: A.List; i, j: INTEGER; td: A.TypeDecl; t: T.Type; e: ObvErrors.Error;
			k: ObvMap.Key; v: ANYPTR; x: LONGINT; hit: BOOLEAN; pre: Map; ptr: T.Pointer;
	BEGIN
		pending := A.NewList(); pre := NIL;
		IF cpDialect THEN
			(* CP: поле записи может ссылаться на указатель, объявленный ниже в том же разделе TYPE *)
			pre := ObvMap.New();
			FOR i := 0 TO decls.len - 1 DO
				td := decls.Get(i)(A.TypeDecl);
				IF (td.type IS A.PointerType) & ~types.Has(td.name^) THEN
					ptr := T.NewPointer(Cat(prefix, td.name^)); pre.Put(Cat(prefix, td.name^)^, ptr); types.Put(td.name^, ptr)
				END
			END;
			placeholders := pre;
			decls := DepOrder(decls)
		END;
		FOR i := 0 TO decls.len - 1 DO
			td := decls.Get(i)(A.TypeDecl);
			IF cpDialect & (td.type IS A.PointerType) & (td.type(A.PointerType).target IS A.RecordType) THEN
				selfDecl := td.name	(* CP: T = POINTER TO RECORD next: T END — имя видно в своей записи *)
			END;
			IF cpDialect & (td.type IS A.RecordType) THEN recDecl := td.name; recSelf := NIL END;
			(* CP: именованный открытый массив (Bytes = ARRAY OF BYTE, String = ARRAY [untagged] OF CHAR) — только для
				параметров и POINTER TO (п. 37); переменная или поле такого типа — ошибка (проверка у имени типа) *)
			t := ResolveTypeExpr(td.type, types, consts, cpDialect, Cat(prefix, td.name^), pending); selfDecl := NIL; recDecl := NIL; recSelf := NIL;
			IF T.Ok() THEN types.Put(td.name^, t)
			ELSIF onError = NIL THEN placeholders := NIL; RETURN
			ELSE
				e := T.err; T.Reset(); onError.Handle(td.name, e);
				IF (pre # NIL) & types.Has(td.name^) & (types.Get(td.name^) IS T.Pointer) & (types.Get(td.name^)(T.Pointer).target = NIL) THEN
					types.Get(td.name^)(T.Pointer).target := T.NewRecord(Cat(prefix, td.name^), NIL);	(* непрозрачный, см. Opaque *)
					types.Put(td.name^, T.NewUnsupported(td.name, e.msg))
				END
			END
		END;
		placeholders := NIL;
		unresolved := A.NewList();
		FOR i := 0 TO pending.len - 1 DO
			ResolvePending(pending.Get(i)(Pending), types);
			IF ~T.Ok() THEN
				IF onError = NIL THEN RETURN END;
				T.Reset(); unresolved.Add(pending.Get(i)(Pending).ptr)
			END
		END;
		IF unresolved.len > 0 THEN
			FOR i := 0 TO types.Slots() - 1 DO
				IF types.At(i, k, v, x) THEN
					hit := FALSE; FOR j := 0 TO unresolved.len - 1 DO IF unresolved.Get(j) = v THEN hit := TRUE END END;
					IF hit THEN types.Put(k^, T.NewUnsupported(S(k^), S("pointer base type cannot be resolved"))) END
				END
			END
		END
	END ResolveTypeSection;

	(* --- аннотации ----------------------------------------------------- *)

	PROCEDURE Lower (ch: CHAR): CHAR;
	BEGIN
		RETURN ObvStr.Lower(ch)
	END Lower;

	PROCEDURE MatchWord (IN s: ARRAY OF CHAR; VAR i: INTEGER; IN w: ARRAY OF CHAR): BOOLEAN;
	(* w без учёта регистра; пробел в w — \s+ *)
		VAR j, k: INTEGER;
	BEGIN
		j := i; k := 0;
		WHILE w[k] # 0X DO
			IF w[k] = " " THEN
				IF ~ObvStr.IsSpace(s[j]) THEN RETURN FALSE END;
				WHILE ObvStr.IsSpace(s[j]) DO INC(j) END
			ELSE
				IF Lower(s[j]) # w[k] THEN RETURN FALSE END;
				INC(j)
			END;
			INC(k)
		END;
		i := j;
		RETURN TRUE
	END MatchWord;

	PROCEDURE ClauseHead (IN s: ARRAY OF CHAR; OUT kw: ARRAY OF CHAR; OUT rest: INTEGER): BOOLEAN;
	(* _CLAUSE_RE на строке без краевых пробелов: kw — нормализованное слово, rest — начало хвоста *)
		CONST words = "module invariant|global invariant|trusted global invariant|trusted reason|exported invariant|requires|ensures|variant|decreases|modifies|reads|invariant|calls|function|definition|measure|axiom|lemma|lean|";
		VAR w: ARRAY 32 OF CHAR; i, k, n: INTEGER; ws: ARRAY 256 OF CHAR;
	BEGIN
		i := 0;
		IF MatchWord(s, i, "nocallback") & (s[i] = 0X) THEN kw := "nocallback"; rest := i; RETURN TRUE END;	(* (*@ nocallback *): без двоеточия *)
		ws := words; k := 0;
		WHILE ws[k] # 0X DO
			n := 0; WHILE ws[k] # "|" DO w[n] := ws[k]; INC(n); INC(k) END; w[n] := 0X; INC(k);
			i := 0;
			IF MatchWord(s, i, w) THEN
				WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
				IF s[i] = ":" THEN
					INC(i); WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
					kw := w$; rest := i;
					RETURN TRUE
				END
			END
		END;
		RETURN FALSE
	END ClauseHead;

	PROCEDURE StripStr (IN s: ARRAY OF CHAR; from, to: INTEGER): Str;
	BEGIN
		WHILE (from < to) & ObvStr.IsSpace(s[from]) DO INC(from) END;
		WHILE (to > from) & ObvStr.IsSpace(s[to - 1]) DO DEC(to) END;
		RETURN ObvStr.Sub(s, from, to - from)
	END StripStr;

	PROCEDURE SplitAnnotation* (blk: A.Annotation): A.List;
	(** split_annotation: список RawClause; ошибка — T.Fail. *)
		VAR out: A.List; cur: RawClause; c: Str; i, start, idx, rest, n: INTEGER; text: Str; kw: ARRAY 32 OF CHAR;
			b: Builder;
	BEGIN
		out := A.NewList(); cur := NIL; c := blk.content; n := ObvStr.Len(c^);
		i := 0; idx := 0;
		WHILE i < n DO
			start := i;
			WHILE (i < n) & ~ObvStr.IsLineBreak(c[i]) DO INC(i) END;
			text := StripStr(c^, start, i);
			IF i < n THEN
				IF (c[i] = 0DX) & (i + 1 < n) & (c[i + 1] = 0AX) THEN INC(i) END;
				INC(i)
			END;
			IF text^ # "" THEN
				IF ClauseHead(text^, kw, rest) THEN
					IF cur # NIL THEN out.Add(cur) END;
					NEW(cur); cur.keyword := S(kw); cur.text := StripStr(text^, rest, ObvStr.Len(text^)); cur.line := blk.line + idx
				ELSE
					IF cur = NIL THEN
						T.FailS("annotation must start with a clause keyword (requires/ensures/...)", blk.line + idx, blk.col);
						RETURN out
					END;
					b := ObvStr.NewBuilder(); b.AddStr(cur.text); b.Char(" "); b.AddStr(text);
					c := b.Done(); cur.text := StripStr(c^, 0, ObvStr.Len(c^)); c := blk.content
				END
			END;
			INC(idx)
		END;
		IF cur # NIL THEN out.Add(cur) END;
		RETURN out
	END SplitAnnotation;

	(* --- проверка выражений спецификаций ------------------------------- *)

	PROCEDURE SpecCount (fn: SpecFunction; got: INTEGER; e: A.Expr);
		VAR b: Builder;
	BEGIN
		b := Msg("specification function ", fn.name, " expects "); b.Int(fn.params.len); b.Add(" argument(s), got ");
		b.Int(got); T.FailB(b, e.line, e.col)
	END SpecCount;

	PROCEDURE CheckRec (VAR c: Chk; e: A.Expr; inOld: BOOLEAN; bound: Map);
		VAR i: INTEGER; se: A.SetElem; inner: Map; b: Builder; dup: BOOLEAN; name: Str; fn: SpecFunction;
			cal: A.Field; a0: A.Expr;
	BEGIN
		IF ~T.Ok() THEN RETURN END;
		WITH e: A.IntLit DO
		| e: A.BoolLit DO
		| e: A.CharLit DO
		| e: A.StrLit DO
		| e: A.NilLit DO
		| e: A.RealLit DO
		| e: A.Deref DO CheckRec(c, e.base, inOld, bound)
		| e: A.TypeGuard DO CheckRec(c, e.base, inOld, bound)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); CheckRec(c, se.first, inOld, bound);
				IF se.last # NIL THEN CheckRec(c, se.last, inOld, bound) END
			END
		| e: A.Ident DO
			IF bound.Has(e.name^) OR c.allowed.Has(e.name^) THEN RETURN END;
			b := ObvStr.NewBuilder();
			IF c.localNames.Has(e.name^) THEN b.Add("local variable "); b.Repr(e.name^); b.Add(" may not be referenced in ")
			ELSE b.Add("unknown identifier "); b.Repr(e.name^); b.Add(" in ")
			END;
			b.AddStr(c.where); T.FailB(b, e.line, e.col)
		| e: A.QuantExpr DO
			IF (e.kind^ # "forall") & (e.kind^ # "exists") THEN
				b := Msg("unknown quantifier ", e.kind, " in "); b.AddStr(c.where); T.FailB(b, e.line, e.col); RETURN
			END;
			dup := FALSE; FOR i := 0 TO e.vars.len - 1 DO IF e.vars.Index(e.vars.Get(i)^) # i THEN dup := TRUE END END;
			IF (e.vars.len = 0) OR dup THEN
				T.FailS("quantifier bound variables must be distinct and non-empty", e.line, e.col); RETURN
			END;
			FOR i := 0 TO e.vars.len - 1 DO
				IF c.spec.Has(e.vars.Get(i)^) THEN
					T.FailB(Msg("quantifier variable ", e.vars.Get(i), " collides with a specification function"), e.line, e.col);
					RETURN
				END
			END;
			inner := ObvScopes.CopyMap(bound);
			FOR i := 0 TO e.vars.len - 1 DO Incl(inner, e.vars.Get(i)) END;
			CheckRec(c, e.domain, inOld, inner); CheckRec(c, e.body, inOld, inner)
		| e: A.ResultExpr DO
			IF ~c.allowResult THEN b := ObvStr.NewBuilder(); b.Add("'result' is not allowed in "); b.AddStr(c.where); T.FailB(b, e.line, e.col)
			ELSIF inOld THEN T.FailS("'result' cannot appear inside 'old(...)'", e.line, e.col)
			END
		| e: A.OldExpr DO
			IF ~c.allowOld THEN b := ObvStr.NewBuilder(); b.Add("'old' is not allowed in "); b.AddStr(c.where); T.FailB(b, e.line, e.col); RETURN END;
			CheckRec(c, e.inner, TRUE, bound)
		| e: A.Field DO CheckRec(c, e.base, inOld, bound)
		| e: A.Index DO CheckRec(c, e.base, inOld, bound); CheckRec(c, e.index, inOld, bound)
		| e: A.CallExpr DO
			IF e.callee IS A.Ident THEN name := e.callee(A.Ident).name ELSE name := NIL END;
			IF (name # NIL) & (name^ = "LEN") THEN
				IF e.args.len # 1 THEN T.FailS("LEN expects exactly one argument", e.line, e.col); RETURN END;
				CheckRec(c, e.args.Get(0)(A.Expr), inOld, bound); RETURN
			END;
			IF (name # NIL) & ((name^ = "ORD") OR (name^ = "CHR") OR (name^ = "ABS") OR (name^ = "ODD") OR (name^ = "ASR")) THEN
				FOR i := 0 TO e.args.len - 1 DO CheckRec(c, e.args.Get(i)(A.Expr), inOld, bound) END;
				RETURN
			END;
			IF (name # NIL) & (name^ = "ITE") & ~c.spec.Has(name^) THEN	(* ITE(c, a, b): условное выражение спецификаций (10.2) *)
				IF e.args.len # 3 THEN T.FailS("ITE expects three arguments (condition, then, else)", e.line, e.col); RETURN END;
				FOR i := 0 TO e.args.len - 1 DO CheckRec(c, e.args.Get(i)(A.Expr), inOld, bound) END;
				RETURN
			END;
			IF (name # NIL) & ((name^ = "COUNT") OR (name^ = "PERM")) & ~c.spec.Has(name^) THEN	(* COUNT(a, v, lo, hi), PERM(a, b, lo, hi) (10.11) *)
				IF e.args.len # 4 THEN T.FailB(Msg("", name, " expects four arguments"), e.line, e.col); RETURN END;
				FOR i := 0 TO e.args.len - 1 DO CheckRec(c, e.args.Get(i)(A.Expr), inOld, bound) END;
				RETURN
			END;
			IF (name # NIL) & (name^ = "DISJOINT") & ~c.spec.Has(name^) THEN	(* DISJOINT(p, q): объекты по адресам не пересекаются (Formal.Disjoint) *)
				IF e.args.len # 2 THEN T.FailS("DISJOINT expects two pointers", e.line, e.col); RETURN END;
				CheckRec(c, e.args.Get(0)(A.Expr), inOld, bound); CheckRec(c, e.args.Get(1)(A.Expr), inOld, bound);
				RETURN
			END;
			IF (name # NIL) & (name^ = "PACKED") & ~c.spec.Has(name^) THEN	(* PACKED(p): объект упакован (Formal.Packed, TASK.md 16) *)
				IF e.args.len # 1 THEN T.FailS("PACKED expects one pointer", e.line, e.col); RETURN END;
				CheckRec(c, e.args.Get(0)(A.Expr), inOld, bound);
				RETURN
			END;
			IF (name # NIL) & ((name^ = "Reach") OR (name^ = "ListLen")) & ~c.spec.Has(name^) THEN
				IF (e.args.len # 3) OR ~(e.args.Get(2) IS A.Ident) THEN
					b := ObvStr.NewBuilder(); b.AddStr(name); b.Add(" expects (x, y, field): two pointers and a pointer field name");
					T.FailB(b, e.line, e.col); RETURN
				END;
				CheckRec(c, e.args.Get(0)(A.Expr), inOld, bound); CheckRec(c, e.args.Get(1)(A.Expr), inOld, bound);
				RETURN
			END;
			IF (name # NIL) & c.spec.Has(name^) THEN
				fn := c.spec.Get(name^)(SpecFunction);
				IF e.args.len # fn.params.len THEN SpecCount(fn, e.args.len, e); RETURN END;
				FOR i := 0 TO e.args.len - 1 DO CheckRec(c, e.args.Get(i)(A.Expr), inOld, bound) END;
				RETURN
			END;
			IF (e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident) & (e.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				cal := e.callee(A.Field);
				IF ~c.system THEN T.FailS("SYSTEM is not imported in this module", e.line, e.col); RETURN END;
				IF cal.name^ = "GET" THEN
					IF e.args.len # 1 THEN T.FailS("SYSTEM.GET in a specification expects exactly one address argument", e.line, e.col); RETURN END;
					CheckRec(c, e.args.Get(0)(A.Expr), inOld, bound); RETURN
				END;
				IF e.args.len > 0 THEN a0 := e.args.Get(0)(A.Expr) ELSE a0 := NIL END;
				IF cal.name^ = "SIZE" THEN
					IF (e.args.len # 1) OR ~(a0 IS A.Ident) OR ~c.typeNames.Has(a0(A.Ident).name^) THEN
						T.FailS("SYSTEM.SIZE expects a known type name", e.line, e.col)
					END;
					RETURN
				END;
				IF cal.name^ = "VAL" THEN
					IF (e.args.len # 2) OR ~(a0 IS A.Ident) OR ~c.typeNames.Has(a0(A.Ident).name^) THEN
						T.FailS("SYSTEM.VAL expects a known type name and a value expression", e.line, e.col); RETURN
					END;
					CheckRec(c, e.args.Get(1)(A.Expr), inOld, bound); RETURN
				END;
				b := ObvStr.NewBuilder(); b.Add("SYSTEM."); b.AddStr(cal.name);
				b.Add(" is not allowed in specifications (only GET/SIZE/VAL are supported)"); T.FailB(b, e.line, e.col);
				RETURN
			END;
			T.FailS("user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed)", e.line, e.col)
		| e: A.BinOp DO
			IF e.op^ = "IS" THEN	(* справа — имя типа: разрешённое (A.TypeRef, контракт заглушки) или тип модуля *)
				CheckRec(c, e.left, inOld, bound);
				IF ~T.Ok() OR (e.right IS A.TypeRef) THEN RETURN END;
				IF ~(e.right IS A.Ident) OR ~c.typeNames.Has(e.right(A.Ident).name^) OR (c.typeNames.Get(e.right(A.Ident).name^) # NIL) THEN
					b := ObvStr.NewBuilder(); b.Add("IS in "); b.AddStr(c.where);
					b.Add(" needs a pointer parameter and a known pointer type name"); T.FailB(b, e.line, e.col)
				END;
				RETURN
			END;
			CheckRec(c, e.left, inOld, bound); CheckRec(c, e.right, inOld, bound)
		| e: A.UnOp DO CheckRec(c, e.operand, inOld, bound)
		ELSE
			b := ObvStr.NewBuilder(); b.Add("unsupported expression in "); b.AddStr(c.where); T.FailB(b, e.line, e.col)
		END
	END CheckRec;

	PROCEDURE CheckContractExpr* (e: A.Expr; allowed, localNames: Map; allowOld, allowResult: BOOLEAN; where: Str;
		typeNames: Map; system: BOOLEAN; spec: Map);
	(** _check_contract_expr *)
		VAR c: Chk;
	BEGIN
		c.allowed := allowed; c.localNames := localNames; c.allowOld := allowOld; c.allowResult := allowResult;
		c.where := where; c.system := system;
		IF typeNames = NIL THEN c.typeNames := NewSet() ELSE c.typeNames := typeNames END;
		IF spec = NIL THEN c.spec := ObvMap.New() ELSE c.spec := spec END;
		CheckRec(c, e, FALSE, NewSet())
	END CheckContractExpr;

	(* --- вывод типа определений ---------------------------------------- *)

	PROCEDURE SpecComparable (a, b: T.Type): BOOLEAN;
	BEGIN
		IF (a IS T.Prim) & (b IS T.Prim) THEN RETURN a.kind = b.kind END;
		IF (a IS T.Array) & (b IS T.Array) THEN
			IF (a(T.Array).elem IS T.Record) OR (b(T.Array).elem IS T.Record) THEN RETURN FALSE END;
			RETURN a(T.Array).elem.kind = b(T.Array).elem.kind
		END;
		RETURN FALSE
	END SpecComparable;

	PROCEDURE SpecSameType* (a, b: T.Type): BOOLEAN;
		VAR x, y: T.Array;
	BEGIN
		IF (a IS T.Prim) & (b IS T.Prim) THEN RETURN a.kind = b.kind END;
		IF (a IS T.Array) & (b IS T.Array) THEN
			x := a(T.Array); y := b(T.Array);
			IF (x.elem IS T.Record) OR (y.elem IS T.Record) THEN
				RETURN (x.elem = y.elem) & (x.open = y.open) & (x.open OR (x.length = y.length))
			END;
			RETURN (x.elem.kind = y.elem.kind) & (x.open = y.open) & (x.open OR (x.length = y.length))
		END;
		RETURN a = b
	END SpecSameType;

	PROCEDURE InferSpecType* (e: A.Expr; env: Map; spec: Map; where: Str): T.Type;
		VAR b: Builder; i: INTEGER; dup: BOOLEAN; env2: Map; dt, bt, base, idx, at, l, r, opd: T.Type; f: T.Field;
			fn: SpecFunction; prm: T.Param; arg: A.Expr; op: Str; x: ANYPTR;

		PROCEDURE Is (t: T.Type; k: INTEGER): BOOLEAN;
		BEGIN
			RETURN T.IsPrimKind(t, k)
		END Is;

	BEGIN
		WITH e: A.IntLit DO RETURN T.intT
		| e: A.BoolLit DO RETURN T.boolT
		| e: A.CharLit DO RETURN T.charT
		| e: A.Ident DO
			x := env.Get(e.name^);
			IF x = NIL THEN
				b := Msg("unknown identifier ", e.name, " in "); b.AddStr(where); T.FailB(b, e.line, e.col); RETURN NIL
			END;
			RETURN x(T.Type)
		| e: A.QuantExpr DO
			dup := FALSE; FOR i := 0 TO e.vars.len - 1 DO IF e.vars.Index(e.vars.Get(i)^) # i THEN dup := TRUE END END;
			IF (e.vars.len = 0) OR dup THEN T.FailS("quantifier bound variables must be distinct and non-empty", e.line, e.col); RETURN NIL END;
			FOR i := 0 TO e.vars.len - 1 DO
				IF spec.Has(e.vars.Get(i)^) THEN
					T.FailB(Msg("quantifier variable ", e.vars.Get(i), " collides with a specification function"), e.line, e.col);
					RETURN NIL
				END
			END;
			env2 := ObvScopes.CopyMap(env);
			FOR i := 0 TO e.vars.len - 1 DO env2.Put(e.vars.Get(i)^, T.intT) END;
			dt := InferSpecType(e.domain, env2, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			bt := InferSpecType(e.body, env2, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			IF ~Is(dt, T.bool) THEN T.FailS("quantifier domain must be BOOLEAN", e.domain.line, e.domain.col); RETURN NIL END;
			IF ~Is(bt, T.bool) THEN T.FailS("quantifier body must be BOOLEAN", e.body.line, e.body.col); RETURN NIL END;
			RETURN T.boolT
		| e: A.Field DO
			base := InferSpecType(e.base, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			IF ~(base IS T.Record) THEN T.FailB(Msg("field ", e.name, " is selected from a non-record value"), e.line, e.col); RETURN NIL END;
			f := base(T.Record).FieldOf(e.name^); IF ~T.Ok() THEN RETURN NIL END;
			IF f = NIL THEN
				b := ObvStr.NewBuilder(); b.Add("record "); b.Repr(base.name^); b.Add(" has no field "); b.Repr(e.name^);
				T.FailB(b, e.line, e.col); RETURN NIL
			END;
			RETURN f.type
		| e: A.Index DO
			base := InferSpecType(e.base, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			idx := InferSpecType(e.index, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			IF ~(base IS T.Array) THEN T.FailS("index selection requires an array", e.line, e.col); RETURN NIL END;
			IF ~Is(idx, T.int) THEN T.FailS("array index must have type INTEGER", e.index.line, e.index.col); RETURN NIL END;
			RETURN base(T.Array).elem
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "LEN") THEN
				IF e.args.len # 1 THEN T.FailS("LEN expects one argument", e.line, e.col); RETURN NIL END;
				arg := e.args.Get(0)(A.Expr);
				at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~(at IS T.Array) THEN T.FailS("LEN expects an array argument", arg.line, arg.col); RETURN NIL END;
				RETURN T.intT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "PERM") & ~spec.Has("PERM") THEN
				IF e.args.len # 4 THEN T.FailS("PERM expects four arguments (array, array, lo, hi)", e.line, e.col); RETURN NIL END;
				FOR i := 0 TO 1 DO
					arg := e.args.Get(i)(A.Expr);
					at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
					IF ~(at IS T.Array) OR ~Is(at(T.Array).elem, T.int) THEN
						T.FailS("PERM expects two arrays of INTEGER as its first arguments", arg.line, arg.col); RETURN NIL
					END
				END;
				FOR i := 2 TO 3 DO
					arg := e.args.Get(i)(A.Expr);
					at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
					IF ~Is(at, T.int) THEN T.FailS("PERM: lo and hi must be INTEGER", arg.line, arg.col); RETURN NIL END
				END;
				RETURN T.boolT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "COUNT") & ~spec.Has("COUNT") THEN
				IF e.args.len # 4 THEN T.FailS("COUNT expects four arguments (array, value, lo, hi)", e.line, e.col); RETURN NIL END;
				arg := e.args.Get(0)(A.Expr);
				at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~(at IS T.Array) OR ~Is(at(T.Array).elem, T.int) THEN
					T.FailS("COUNT expects an array of INTEGER as its first argument", arg.line, arg.col); RETURN NIL
				END;
				FOR i := 1 TO 3 DO
					arg := e.args.Get(i)(A.Expr);
					at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
					IF ~Is(at, T.int) THEN T.FailS("COUNT: value, lo and hi must be INTEGER", arg.line, arg.col); RETURN NIL END
				END;
				RETURN T.intT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ORD") & ~spec.Has("ORD") THEN	(* ORD(CHAR) — код знака (10.5) *)
				IF e.args.len # 1 THEN T.FailS("ORD expects exactly one argument", e.line, e.col); RETURN NIL END;
				at := InferSpecType(e.args.Get(0)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~(Is(at, T.char) OR Is(at, T.bool)) THEN
					T.FailS("ORD expects a CHAR or BOOLEAN argument", e.args.Get(0)(A.Expr).line, e.args.Get(0)(A.Expr).col); RETURN NIL
				END;
				RETURN T.intT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ODD") & ~spec.Has("ODD") THEN	(* ODD(INTEGER) (10.3) *)
				IF e.args.len # 1 THEN T.FailS("ODD expects exactly one argument", e.line, e.col); RETURN NIL END;
				at := InferSpecType(e.args.Get(0)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~Is(at, T.int) THEN T.FailS("ODD expects an INTEGER argument", e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ASR") & ~spec.Has("ASR") THEN	(* ASR(x, n) (10.3) *)
				IF e.args.len # 2 THEN T.FailS("ASR expects two arguments", e.line, e.col); RETURN NIL END;
				FOR i := 0 TO 1 DO
					at := InferSpecType(e.args.Get(i)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
					IF ~Is(at, T.int) THEN T.FailS("ASR expects INTEGER arguments", e.line, e.col); RETURN NIL END
				END;
				RETURN T.intT
			END;
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ITE") & ~spec.Has("ITE") THEN
				IF e.args.len # 3 THEN T.FailS("ITE expects three arguments (condition, then, else)", e.line, e.col); RETURN NIL END;
				at := InferSpecType(e.args.Get(0)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~Is(at, T.bool) THEN T.FailS("ITE condition must be BOOLEAN", e.args.Get(0)(A.Expr).line, e.args.Get(0)(A.Expr).col); RETURN NIL END;
				l := InferSpecType(e.args.Get(1)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				r := InferSpecType(e.args.Get(2)(A.Expr), env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
				IF ~(Is(l, T.int) & Is(r, T.int) OR Is(l, T.bool) & Is(r, T.bool)) THEN
					T.FailS("ITE branches must both be INTEGER or both BOOLEAN", e.line, e.col); RETURN NIL
				END;
				RETURN l
			END;
			IF (e.callee IS A.Ident) & spec.Has(e.callee(A.Ident).name^) THEN
				fn := spec.Get(e.callee(A.Ident).name^)(SpecFunction);
				IF e.args.len # fn.params.len THEN SpecCount(fn, e.args.len, e); RETURN NIL END;
				FOR i := 0 TO e.args.len - 1 DO
					prm := fn.params.Get(i)(T.Param); arg := e.args.Get(i)(A.Expr);
					at := InferSpecType(arg, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
					IF ~T.ParamAccepts(prm.type, at) THEN
						b := Msg("argument for ", prm.name, " of specification function "); b.Repr(fn.name^);
						b.Add(": expected "); T.Ref(prm.type, b); b.Add(", got "); T.Ref(at, b);
						T.FailB(b, arg.line, arg.col); RETURN NIL
					END
				END;
				RETURN fn.ret
			END;
			b := ObvStr.NewBuilder(); b.Add("only LEN, ORD, ODD, ASR and declared specification helpers may be called in "); b.AddStr(where);
			T.FailB(b, e.line, e.col); RETURN NIL
		| e: A.BinOp DO
			l := InferSpecType(e.left, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			r := InferSpecType(e.right, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			op := e.op;
			IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
				IF ~(Is(l, T.int) & Is(r, T.int)) THEN T.FailB(Msg("operator ", op, " requires INTEGER operands"), e.line, e.col); RETURN NIL END;
				RETURN T.intT
			END;
			IF (op^ = "&") OR (op^ = "OR") OR (op^ = "->") THEN
				IF ~(Is(l, T.bool) & Is(r, T.bool)) THEN T.FailB(Msg("operator ", op, " requires BOOLEAN operands"), e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			IF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
				IF ~(Is(l, T.int) & Is(r, T.int)) THEN T.FailB(Msg("operator ", op, " requires INTEGER operands"), e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			IF (op^ = "=") OR (op^ = "#") THEN
				IF ~SpecComparable(l, r) THEN T.FailB(Msg("operator ", op, " requires compatible operands"), e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			b := Msg("operator ", op, " is not supported in "); b.AddStr(where); T.FailB(b, e.line, e.col); RETURN NIL
		| e: A.UnOp DO
			opd := InferSpecType(e.operand, env, spec, where); IF ~T.Ok() THEN RETURN NIL END;
			IF e.op^ = "-" THEN
				IF ~Is(opd, T.int) THEN T.FailS("unary '-' requires an INTEGER operand", e.line, e.col); RETURN NIL END;
				RETURN T.intT
			END;
			IF e.op^ = "~" THEN
				IF ~Is(opd, T.bool) THEN T.FailS("unary '~' requires a BOOLEAN operand", e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			b := Msg("operator ", e.op, " is not supported in "); b.AddStr(where); T.FailB(b, e.line, e.col); RETURN NIL
		ELSE
			IF (e IS A.StrLit) & (ObvStr.Len(e(A.StrLit).value^) = 1) THEN RETURN T.charT END;
			b := ObvStr.NewBuilder(); b.Add("expression is not allowed in "); b.AddStr(where); T.FailB(b, e.line, e.col);
			RETURN NIL
		END
	END InferSpecType;

	(* --- контракты ----------------------------------------------------- *)

	PROCEDURE ModifiesItems (cl: RawClause; col: INTEGER; rename: Map; out: A.List);
	(* modifies: a, p^.f, HEAP — элементы через запятую верхнего уровня (скобки учитываются) *)
		VAR i, start, depth, n: INTEGER; s, piece: Str; e: A.Expr; err: ObvErrors.Error;
	BEGIN
		s := cl.text; n := ObvStr.Len(s^); i := 0; start := 0; depth := 0;
		WHILE i <= n DO
			IF (i = n) OR (s[i] = ",") & (depth = 0) THEN
				piece := StripStr(s^, start, i);
				IF piece^ # "" THEN
					ObvO7Parse.ParseSpecExpression(piece, cl.line, e, err);
					IF err # NIL THEN ParseErr(err); RETURN END;
					IF (rename # NIL) & (rename.Count() > 0) THEN ObvScopes.RenameExpr(e, rename) END;
					out.Add(e)
				ELSIF i < n THEN T.FailS("modifies clause: empty item", cl.line, col); RETURN
				END;
				start := i + 1
			ELSIF (s[i] = "(") OR (s[i] = "[") THEN INC(depth)
			ELSIF (s[i] = ")") OR (s[i] = "]") THEN DEC(depth)
			END;
			INC(i)
		END
	END ModifiesItems;

	PROCEDURE FoldQual* (e: A.Expr; consts, vars: Map): A.Expr;
	(** выражение аннотации разобрано без псевдонимов импорта: M.x (A.Field над A.Ident M) — квалифицированная константа
		импорта, если "M.x" есть в consts, а M не переменная (vars: параметры, глобальные, локальные, переменные кванторов);
		такое обозначение заменяется одним A.Ident "M.x", как его строит разбор модуля (O7Parse.Qualident) *)
		VAR i: INTEGER; se: A.SetElem; inner: Map; q: Str;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Field DO
			IF (e.base IS A.Ident) & ~vars.Has(e.base(A.Ident).name^) THEN
				q := Cat3(e.base(A.Ident).name^, ".", e.name^);
				IF consts.Has(q^) OR vars.Has(q^) THEN RETURN A.NewIdent(q, e.base.line, e.base.col) END	(* и импортная переменная M.x (TASK.md 16) *)
			END;
			e.base := FoldQual(e.base, consts, vars)
		| e: A.Deref DO e.base := FoldQual(e.base, consts, vars)
		| e: A.TypeGuard DO e.base := FoldQual(e.base, consts, vars)
		| e: A.Index DO e.base := FoldQual(e.base, consts, vars); e.index := FoldQual(e.index, consts, vars)
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, FoldQual(e.args.Get(i)(A.Expr), consts, vars)) END
		| e: A.BinOp DO e.left := FoldQual(e.left, consts, vars); e.right := FoldQual(e.right, consts, vars)
		| e: A.UnOp DO e.operand := FoldQual(e.operand, consts, vars)
		| e: A.OldExpr DO e.inner := FoldQual(e.inner, consts, vars)
		| e: A.QuantExpr DO
			inner := ObvScopes.CopyMap(vars);
			FOR i := 0 TO e.vars.len - 1 DO Incl(inner, e.vars.Get(i)) END;
			e.domain := FoldQual(e.domain, consts, inner); e.body := FoldQual(e.body, consts, inner)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := FoldQual(se.first, consts, vars); se.last := FoldQual(se.last, consts, vars)
			END
		ELSE
		END;
		RETURN e
	END FoldQual;

	PROCEDURE FoldIs* (e: A.Expr; typeNames: Map; params: A.List): A.Expr;
	(** имя типа справа от IS (выражение аннотации разобрано без псевдонимов импорта: M.T — A.Field над A.Ident M)
		становится A.Ident "M.T"/"T", если оно есть в typeNames. Значения typeNames — типы (ObvTypes.Type, заглушка):
		тогда A.TypeRef с разрешённым типом, и только для «параметр-указатель IS тип-указатель на запись» — иначе имя
		остаётся A.Field/A.Ident и CheckContractExpr отвергает предложение *)
		VAR i, k: INTEGER; se: A.SetElem; q: Str; x: ANYPTR; ok: BOOLEAN; prm: T.Param;
	BEGIN
		IF (e = NIL) OR (typeNames = NIL) THEN RETURN e END;
		WITH e: A.BinOp DO
			IF e.op^ = "IS" THEN
				q := NIL;
				IF (e.right IS A.Field) & (e.right(A.Field).base IS A.Ident) THEN
					q := Cat3(e.right(A.Field).base(A.Ident).name^, ".", e.right(A.Field).name^)
				ELSIF (e.right IS A.Ident) & ~(e.right IS A.TypeRef) THEN q := e.right(A.Ident).name
				END;
				IF (q # NIL) & typeNames.Has(q^) THEN
					x := typeNames.Get(q^);
					IF x = NIL THEN e.right := A.NewIdent(q, e.right.line, e.right.col)
					ELSIF (x IS T.Pointer) & (x(T.Pointer).target # NIL) & (x(T.Pointer).arr = NIL) & (e.left IS A.Ident) THEN
						ok := FALSE;
						FOR k := 0 TO params.len - 1 DO
							prm := params.Get(k)(T.Param);
							IF (prm.name^ = e.left(A.Ident).name^) & (prm.type # NIL) & (prm.type IS T.Pointer)
								& (prm.type(T.Pointer).target # NIL) & (prm.type(T.Pointer).arr = NIL) THEN ok := TRUE
							END
						END;
						IF ok THEN e.right := A.NewTypeRef(q, x, e.right.line, e.right.col) END
					END
				END
			ELSE e.left := FoldIs(e.left, typeNames, params); e.right := FoldIs(e.right, typeNames, params)
			END
		| e: A.UnOp DO e.operand := FoldIs(e.operand, typeNames, params)
		| e: A.OldExpr DO e.inner := FoldIs(e.inner, typeNames, params)
		(* в кванторе не сворачивается: связанная переменная может заслонить параметр *)
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, FoldIs(e.args.Get(i)(A.Expr), typeNames, params)) END
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := FoldIs(se.first, typeNames, params); se.last := FoldIs(se.last, typeNames, params)
			END
		ELSE
		END;
		RETURN e
	END FoldIs;

	PROCEDURE BuildContract* (procName: Str; blocks, params: A.List; globalNames, consts, localNames: Map; hasResult: BOOLEAN;
		typeNames: Map; system: BOOLEAN; spec: Map; rename: Map): A.Contract;
	(** build_contract *)
		VAR c: A.Contract; i, j, k: INTEGER; blk: A.Annotation; clauses: A.List; cl: RawClause; e: A.Expr;
			err: ObvErrors.Error; allowed: Map; b: Builder; where: Str;
	BEGIN
		c := NewContract();
		FOR i := 0 TO blocks.len - 1 DO
			blk := blocks.Get(i)(A.Annotation);
			clauses := SplitAnnotation(blk); IF ~T.Ok() THEN RETURN c END;
			FOR j := 0 TO clauses.len - 1 DO
				cl := clauses.Get(j)(RawClause);
				IF cl.keyword^ = "nocallback" THEN c.noCallback := TRUE	(* синхронно не зовёт чужой код (раздел 17) *)
				ELSIF cl.keyword^ = "calls" THEN
					IF cl.text^ # "contract" THEN T.FailS("calls clause: only 'calls: contract' is supported", cl.line, blk.col); RETURN c END;
					c.modular := TRUE
				ELSIF cl.keyword^ = "modifies" THEN	(* рамка: список обозначений через запятую; пусто — ничего *)
					IF c.modifies = NIL THEN c.modifies := A.NewList() END;
					ModifiesItems(cl, blk.col, rename, c.modifies); IF ~T.Ok() THEN RETURN c END
				ELSIF (cl.keyword^ # "function") & (cl.keyword^ # "definition") & (cl.keyword^ # "measure")
					& (cl.keyword^ # "lemma") & (cl.keyword^ # "lean") THEN
					IF (cl.keyword^ # "requires") & (cl.keyword^ # "ensures") & (cl.keyword^ # "decreases") THEN
						T.FailB(Msg("annotation keyword ", cl.keyword, " is not supported in the Phase-1 prototype"), cl.line, blk.col);
						RETURN c
					END;
					IF cl.text^ = "" THEN
						b := ObvStr.NewBuilder(); b.Add("empty "); b.AddStr(cl.keyword); b.Add(" clause");
						T.FailB(b, cl.line, blk.col); RETURN c
					END;
					ObvO7Parse.ParseSpecExpression(cl.text, cl.line, e, err);
					IF err # NIL THEN ParseErr(err); RETURN c END;
					IF (rename # NIL) & (rename.Count() > 0) THEN ObvScopes.RenameExpr(e, rename) END;
					allowed := NewSet();
					FOR k := 0 TO params.len - 1 DO Incl(allowed, params.Get(k)(T.Param).name) END;
					InclKeys(allowed, globalNames); InclKeys(allowed, localNames);
					e := FoldQual(e, consts, allowed); e := FoldIs(e, typeNames, params);
					allowed := NewSet();
					FOR k := 0 TO params.len - 1 DO Incl(allowed, params.Get(k)(T.Param).name) END;
					InclKeys(allowed, globalNames); InclKeys(allowed, consts);
					b := ObvStr.NewBuilder(); b.AddStr(cl.keyword); b.Add(" of "); b.AddStr(procName); where := b.Done();
					IF cl.keyword^ = "requires" THEN
						CheckContractExpr(e, allowed, localNames, FALSE, FALSE, where, typeNames, system, spec);
						IF ~T.Ok() THEN RETURN c END;
						c.requires.Add(e)
					ELSIF cl.keyword^ = "decreases" THEN	(* мера рекурсии (13.9): как requires — без result и old *)
						CheckContractExpr(e, allowed, localNames, FALSE, FALSE, where, typeNames, system, spec);
						IF ~T.Ok() THEN RETURN c END;
						IF c.decreases = NIL THEN c.decreases := A.NewList() END;
						c.decreases.Add(e)
					ELSE
						CheckContractExpr(e, allowed, localNames, TRUE, hasResult, where, typeNames, system, spec);
						IF ~T.Ok() THEN RETURN c END;
						c.ensures.Add(e);
						IF blk.target # NIL THEN c.summaryEnsures.Add(e) END
					END
				END
			END
		END;
		RETURN c
	END BuildContract;

END ObvSemCore.
