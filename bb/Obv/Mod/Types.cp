MODULE ObvTypes;
(** Типы верификатора (typesys.py) и состояние первой семантической ошибки.
	Исключений в CP нет: семантический проход запоминает первую ошибку в err
	(Fail), процедуры после вызова проверяют Ok() — так «ловится» ровно то
	исключение, что подняла бы Python-версия. Try/Catch — сохранить и
	сбросить err вокруг участка (заглушки, ленивые поля). *)

	IMPORT ObvStr, ObvErrors, ObvAst;

	CONST
		int* = 0; bool* = 1; char* = 2; set* = 3; real* = 4; string* = 5;
		array* = 6; record* = 7; pointer* = 8; proc* = 9; unsupported* = 10;
		setBits* = 32;
		lenField* = "$len"; dataField* = "$data";	(** поля носителя POINTER TO ARRAY *)

	VAR
		charMax-: INTEGER;	(** 255 (Oberon-07, OBNC); 65535 в --dialect cp: CHAR в BlackBox 16-битный *)

	TYPE
		Str* = ObvStr.Str;
		List = ObvAst.List;

		Type* = POINTER TO ABSTRACT RECORD
			kind-: INTEGER;
			name*: Str	(** str(t); у массива — NIL, см. Ref *)
		END;
		Prim* = POINTER TO RECORD (Type) END;
		Array* = POINTER TO RECORD (Type)
			open*: BOOLEAN;
			length*: LONGINT;
			elem*: Type
		END;
		Field* = POINTER TO RECORD name*: Str; type*: Type END;
		Record* = POINTER TO RECORD (Type)
			fields*: List;	(** of Field *)
			base*: Record
		END;
		Pointer* = POINTER TO RECORD (Type)
			target*: Record;
			arr*: Array	(** --dialect cp: POINTER TO ARRAY; target — запись-носитель с полями lenField, dataField *)
		END;
		Param* = POINTER TO RECORD	(** ParamInfo *)
			name*: Str; type*: Type; byVar*: BOOLEAN; line*, col*: INTEGER;
			inMode*: BOOLEAN	(** CP IN: запись-параметр сохраняет динамический тип (ObvVc.Variants) *)
		END;
		Proc* = POINTER TO RECORD (Type)
			params*: List;	(** of Param *)
			ret*: Type;
			contract*: ObvAst.Contract;
			consts*: ANYPTR;
			proc*: ANYPTR	(** ProcType.proc: процедура-значение (ObvVc), иначе NIL *)
		END;
		Unsupported* = POINTER TO RECORD (Type) reason*: Str END;
		Name* = POINTER TO RECORD s*: Str END;	(** строка как ANYPTR (значение ObvMap, элемент List) *)

	VAR
		intT-, boolT-, charT-, setT-, realT-, stringT-: Prim;
		longT-, shortT-, byteT-: Prim;	(** --dialect cp: целые CP со своими диапазонами (вид int) *)
		nilT-: Pointer;
		anyRecT-: Record; anyPtrT-: Pointer;	(** --dialect cp: ANYREC (база всех записей, полей нет) и ANYPTR = POINTER TO ANYREC *)
		err-: ObvErrors.Error;

	(* ошибки *)

	PROCEDURE Fail* (msg: Str; line, col: INTEGER);
	BEGIN
		IF err = NIL THEN err := ObvErrors.New(ObvErrors.semantic, msg, line, col) END
	END Fail;

	PROCEDURE FailB* (b: ObvStr.Builder; line, col: INTEGER);
	BEGIN
		Fail(b.Done(), line, col)
	END FailB;

	PROCEDURE FailS* (IN msg: ARRAY OF CHAR; line, col: INTEGER);
	BEGIN
		Fail(ObvStr.New(msg), line, col)
	END FailS;

	PROCEDURE SetErr* (e: ObvErrors.Error);
	(** Восстановить сохранённое состояние (Try/Catch) или поднять чужую ошибку. *)
	BEGIN
		err := e
	END SetErr;

	PROCEDURE Ok* (): BOOLEAN;
	BEGIN
		RETURN err = NIL
	END Ok;

	(* конструкторы *)

	PROCEDURE Box* (s: Str): Name;
		VAR n: Name;
	BEGIN
		NEW(n); n.s := s;
		RETURN n
	END Box;

	PROCEDURE NewPrim (IN name: ARRAY OF CHAR; kind: INTEGER): Prim;
		VAR p: Prim;
	BEGIN
		NEW(p); p.name := ObvStr.New(name); p.kind := kind;
		RETURN p
	END NewPrim;

	PROCEDURE NewArray* (open: BOOLEAN; length: LONGINT; elem: Type): Array;
		VAR a: Array;
	BEGIN
		NEW(a); a.kind := array; a.open := open; a.length := length; a.elem := elem;
		RETURN a
	END NewArray;

	PROCEDURE NewRecord* (name: Str; base: Record): Record;
		VAR r: Record;
	BEGIN
		NEW(r); r.kind := record; r.name := name; r.base := base; r.fields := ObvAst.NewList();
		RETURN r
	END NewRecord;

	PROCEDURE NewField* (name: Str; t: Type): Field;
		VAR f: Field;
	BEGIN
		NEW(f); f.name := name; f.type := t;
		RETURN f
	END NewField;

	PROCEDURE NewPointer* (name: Str): Pointer;
		VAR p: Pointer;
	BEGIN
		NEW(p); p.kind := pointer; p.name := name;
		RETURN p
	END NewPointer;

	PROCEDURE NewParam* (name: Str; t: Type; byVar: BOOLEAN; line, col: INTEGER): Param;
		VAR p: Param;
	BEGIN
		NEW(p); p.name := name; p.type := t; p.byVar := byVar; p.line := line; p.col := col;
		RETURN p
	END NewParam;

	PROCEDURE NewProc* (name: Str; params: List; ret: Type): Proc;
		VAR p: Proc;
	BEGIN
		NEW(p); p.kind := proc; p.name := name; p.params := params; p.ret := ret;
		RETURN p
	END NewProc;

	PROCEDURE NewUnsupported* (name, reason: Str): Unsupported;
		VAR u: Unsupported;
	BEGIN
		NEW(u); u.kind := unsupported; u.name := name; u.reason := reason;
		RETURN u
	END NewUnsupported;

	(* печать *)

	PROCEDURE Ref* (t: Type; b: ObvStr.Builder);
	(** str(t): имя; массив — ARRAY [n] OF elem. *)
	BEGIN
		IF t = NIL THEN b.Add("<none>")
		ELSIF t IS Array THEN
			WITH t: Array DO
				IF t.open THEN b.Add("ARRAY OF ") ELSIF t.length < 0 THEN b.Add("ARRAY ? OF ") ELSE b.Add("ARRAY "); b.Int(t.length); b.Add(" OF ") END;
				Ref(t.elem, b)
			END
		ELSE b.AddStr(t.name)
		END
	END Ref;

	PROCEDURE RefStr* (t: Type): Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Ref(t, b);
		RETURN b.Done()
	END RefStr;

	PROCEDURE IsKind* (t: Type; kind: INTEGER): BOOLEAN;
	BEGIN
		RETURN (t # NIL) & (t.kind = kind)
	END IsKind;

	PROCEDURE IsPrimKind* (t: Type; kind: INTEGER): BOOLEAN;
	(** isinstance(t, PrimType) and t.kind == kind *)
	BEGIN
		RETURN (t # NIL) & (t IS Prim) & (t.kind = kind)
	END IsPrimKind;

	(* записи *)

	PROCEDURE (r: Record) FieldOf* (IN name: ARRAY OF CHAR): Field, NEW;
	(** RecordType.field: сначала база; поле неподдержанного типа — ошибка без позиции. *)
		VAR f: Field; i: INTEGER; b: ObvStr.Builder;
	BEGIN
		IF r.base # NIL THEN
			f := r.base.FieldOf(name);
			IF (f # NIL) OR ~Ok() THEN RETURN f END
		END;
		FOR i := 0 TO r.fields.len - 1 DO
			f := r.fields.Get(i)(Field);
			IF f.name^ = name THEN
				IF f.type IS Unsupported THEN
					b := ObvStr.NewBuilder(); b.Add("field "); b.AddStr(r.name); b.Char("."); b.Add(name);
					b.Add(" has an unsupported type: "); b.AddStr(f.type(Unsupported).reason);
					FailB(b, 0, 0);
					RETURN NIL
				END;
				RETURN f
			END
		END;
		RETURN NIL
	END FieldOf;

	PROCEDURE (r: Record) Extends* (other: Record): BOOLEAN, NEW;
		VAR c: Record;
	BEGIN
		IF other = anyRecT THEN RETURN TRUE END;	(* CP: всякая запись — расширение ANYREC *)
		c := r; WHILE (c # NIL) & (c # other) DO c := c.base END;
		RETURN c # NIL
	END Extends;

	(* совместимость *)

	PROCEDURE PointerAccepts* (formal, actual: Pointer): BOOLEAN;
	BEGIN
		IF (actual = nilT) OR (formal = actual) THEN RETURN TRUE END;
		IF (formal.target = NIL) OR (actual.target = NIL) THEN RETURN FALSE END;
		RETURN actual.target.Extends(formal.target)
	END PointerAccepts;

	PROCEDURE^ SameType* (a, b: Type): BOOLEAN;
	PROCEDURE^ ElemCompatible* (a, b: Type): BOOLEAN;

	PROCEDURE FormalSame (a, b: Type): BOOLEAN;
	BEGIN
		IF (a IS Array) & (b IS Array) THEN
			RETURN (a(Array).open = b(Array).open) & (a(Array).open OR (a(Array).length = b(Array).length))
				& FormalSame(a(Array).elem, b(Array).elem)
		END;
		RETURN SameType(a, b) & SameType(b, a)
	END FormalSame;

	PROCEDURE ProcSignatureMatches* (a, b: Proc): BOOLEAN;
		VAR i: INTEGER; pa, pb: Param;
	BEGIN
		IF a.params.len # b.params.len THEN RETURN FALSE END;
		FOR i := 0 TO a.params.len - 1 DO
			pa := a.params.Get(i)(Param); pb := b.params.Get(i)(Param);
			IF (pa.byVar # pb.byVar) OR ~FormalSame(pa.type, pb.type) THEN RETURN FALSE END
		END;
		IF (a.ret = NIL) # (b.ret = NIL) THEN RETURN FALSE END;
		RETURN (a.ret = NIL) OR FormalSame(a.ret, b.ret)
	END ProcSignatureMatches;

	PROCEDURE SameLength (a, b: Array): BOOLEAN;
	BEGIN
		RETURN (a.open = b.open) & (a.open OR (a.length = b.length))
	END SameLength;

	PROCEDURE SameType* (a, b: Type): BOOLEAN;
	BEGIN
		IF a = b THEN RETURN TRUE END;
		IF (a IS Prim) & (b IS Prim) THEN RETURN a.kind = b.kind END;
		IF (a IS Pointer) & (b IS Pointer) THEN RETURN PointerAccepts(a(Pointer), b(Pointer)) END;
		IF (a IS Proc) & (b IS Proc) THEN RETURN ProcSignatureMatches(a(Proc), b(Proc)) END;
		IF (a IS Proc) & (b = nilT) THEN RETURN TRUE END;
		IF (a IS Array) & (b IS Array) THEN
			RETURN SameLength(a(Array), b(Array)) & ElemCompatible(a(Array).elem, b(Array).elem)
		END;
		RETURN FALSE
	END SameType;

	PROCEDURE ElemCompatible* (a, b: Type): BOOLEAN;
	BEGIN
		IF (a IS Record) OR (b IS Record) THEN RETURN a = b END;
		IF (a IS Array) OR (b IS Array) THEN
			RETURN (a IS Array) & (b IS Array) & SameLength(a(Array), b(Array))
				& ElemCompatible(a(Array).elem, b(Array).elem)
		END;
		IF (a IS Proc) OR (b IS Proc) THEN
			RETURN (a IS Proc) & (b IS Proc) & ProcSignatureMatches(a(Proc), b(Proc))
		END;
		IF (a IS Pointer) OR (b IS Pointer) THEN
			RETURN (a IS Pointer) & (b IS Pointer) & (PointerAccepts(a(Pointer), b(Pointer)) OR PointerAccepts(b(Pointer), a(Pointer)))
		END;
		RETURN a.kind = b.kind
	END ElemCompatible;

	PROCEDURE ParamAccepts* (formal, actual: Type): BOOLEAN;
	BEGIN
		IF (formal IS Array) & (actual IS Array) THEN
			IF formal(Array).open THEN RETURN ElemCompatible(formal(Array).elem, actual(Array).elem) END;
			RETURN SameLength(formal(Array), actual(Array)) & ElemCompatible(formal(Array).elem, actual(Array).elem)
		END;
		RETURN SameType(formal, actual)
	END ParamAccepts;

	PROCEDURE Reset*;
	BEGIN
		err := NIL
	END Reset;

	PROCEDURE SetWideChar* (wide: BOOLEAN);
	BEGIN
		IF wide THEN charMax := 65535 ELSE charMax := 255 END
	END SetWideChar;

BEGIN
	charMax := 255;
	intT := NewPrim("INTEGER", int); boolT := NewPrim("BOOLEAN", bool); charT := NewPrim("CHAR", char);
	setT := NewPrim("SET", set); realT := NewPrim("REAL", real); stringT := NewPrim("STRING", string);
	nilT := NewPointer(ObvStr.New("NIL"));
	anyRecT := NewRecord(ObvStr.New("ANYREC"), NIL); anyPtrT := NewPointer(ObvStr.New("ANYPTR")); anyPtrT.target := anyRecT;
	longT := NewPrim("LONGINT", int); shortT := NewPrim("SHORTINT", int); byteT := NewPrim("BYTE", int)
END ObvTypes.
