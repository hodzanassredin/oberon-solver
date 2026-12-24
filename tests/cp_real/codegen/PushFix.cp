MODULE CodegenPushFix;
(* Пилот «уровень 2» (docs/findings/codegen_amd64_pilot.md), ошибка А9 (FIXES.md active_bb, коммит bdbca16f):
	срез DevCPLamd64 (Dev/Mod/CPLamd64.cp) после исправления (bdbca16f): GenPush и всё, что он зовёт, — CheckConst,
	GenConst, GenConst32, GenWord, GenDbl, GenCExt — без изменений текста, кроме:
	- DevCPE.GenByte — локальная GenByte: байт x MOD 256 в буфер buf[pc] (у DevCPE — тот же байт в блок кода);
	- GenLinked/GenLinked8 — без списка фиксапов: 4/8 байт смещения (поле адреса в коде);
	- Item: поля BYTE — INTEGER, typ убран, obj — пустой указатель (используется только obj # NIL);
	- Size — модульная переменная, как в DevCPLamd64; её значения (DevCPLamd64.Init) — предусловие.
	Свойство: команда, которой GenPush кладёт значение из памяти, читает из памяти не больше Size[src.form] байт.
	Читаемая ширина берётся декодированием выданных байтов (функции спецификаций MemWidth и др.; буфер — параметр: функции Pure не читают модульные переменные):
	FF /6 без REX.W в 64-битном режиме — push m64 (8 байт), 8B — mov r32/r64, m (4 байта, с REX.W — 8). *)

	IMPORT Formal;

	CONST
		CodeMax = 64;
		(* item modes *)
		Con = 3; Ind = 14; Abs = 15; Stk = 16; Reg = 18;
		(* structure forms *)
		Int8 = 4; Int16 = 5; Int32 = 6; Real32 = 7; Real64 = 8; Set = 9;
		String8 = 10; NilTyp = 11; NoTyp = 12;
		Pointer = 13; ProcTyp = 14; Comp = 15; Char16 = 16; String16 = 17; Int64 = 18;
		(* registers *)
		SP = 4; BP = 5;
		REXW = 48H;
		absolute = 100;

	TYPE
		Object = POINTER TO RECORD END;
		Item = RECORD
			mode, form: INTEGER;
			offset, index, reg, scale: INTEGER;
			obj: Object
		END;

	VAR
		Size: ARRAY 32 OF INTEGER;
		ripTrail: INTEGER;
		buf: ARRAY CodeMax OF INTEGER;	(* модель блока кода DevCPE *)
		pc: INTEGER;

	(* --- функции спецификаций: декодер первой команды по адресу p --- *)

	PROCEDURE IsRex (b: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		RETURN (b >= 40H) & (b < 50H)
	END IsRex;

	PROCEDURE OpAt (IN c: ARRAY OF INTEGER; p: INTEGER): INTEGER;	(* код операции после необязательного REX *)
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		IF (p < 0) OR (p + 1 >= LEN(c)) THEN RETURN -1
		ELSIF IsRex(c[p]) THEN RETURN c[p + 1]
		ELSE RETURN c[p]
		END
	END OpAt;

	PROCEDURE ModRmAt (IN c: ARRAY OF INTEGER; p: INTEGER): INTEGER;	(* байт ModRM за кодом операции *)
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		IF (p < 0) OR (p + 2 >= LEN(c)) THEN RETURN -1
		ELSIF IsRex(c[p]) THEN RETURN c[p + 2]
		ELSE RETURN c[p + 1]
		END
	END ModRmAt;

	PROCEDURE RexWAt (IN c: ARRAY OF INTEGER; p: INTEGER): BOOLEAN;
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		RETURN (p >= 0) & (p < LEN(c)) & IsRex(c[p]) & (c[p] DIV 8 MOD 2 = 1)
	END RexWAt;

	PROCEDURE MemWidth (IN c: ARRAY OF INTEGER; p: INTEGER): INTEGER;	(* байт, читаемых из памяти командой по адресу p *)
	BEGIN
		IF Formal.check THEN Formal.Pure END;
		IF (ModRmAt(c, p) < 0) OR (ModRmAt(c, p) DIV 64 = 3) THEN RETURN 0	(* операнд — регистр *)
		ELSIF (OpAt(c, p) = 0FFH) & (ModRmAt(c, p) DIV 8 MOD 8 = 6) THEN RETURN 8	(* push m64 *)
		ELSIF (OpAt(c, p) = 8BH) & RexWAt(c, p) THEN RETURN 8	(* mov r64, m64 *)
		ELSIF OpAt(c, p) = 8BH THEN RETURN 4	(* mov r32, m32 *)
		ELSE RETURN 0
		END
	END MemWidth;

	(* --- модель DevCPE --- *)

	PROCEDURE GenByte (x: INTEGER);
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((0 <= pc) & (pc < CodeMax));
			Formal.Ensures((pc = Formal.OldInt(pc) + 1) & (buf[Formal.OldInt(pc)] = x MOD 256));
			Formal.Ensures(Formal.Implies((0 <= k) & (k < CodeMax) & (k # Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		buf[pc] := x MOD 256; INC(pc)
	END GenByte;

	(* --- DevCPLamd64 --- *)

	PROCEDURE GenWord (x: INTEGER);
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 2 <= CodeMax));
			Formal.Ensures(pc = Formal.OldInt(pc) + 2);
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		GenByte(x); GenByte(x DIV 256)
	END GenWord;

	PROCEDURE GenDbl (x: INTEGER);
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 4 <= CodeMax));
			Formal.Ensures(pc = Formal.OldInt(pc) + 4);
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		GenByte(x); GenByte(x DIV 256); GenByte(x DIV 10000H); GenByte(x DIV 1000000H)
	END GenDbl;

	PROCEDURE GenLinked (VAR x: Item; type: INTEGER);	(* без фиксапа: поле disp32 *)
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			Formal.Ensures((x.mode = Formal.OldInt(x.mode)) & (x.form = Formal.OldInt(x.form)));
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 4 <= CodeMax));
			Formal.Ensures(pc = Formal.OldInt(pc) + 4);
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		GenDbl(x.offset)
	END GenLinked;

	PROCEDURE GenLinked8 (VAR x: Item; type: INTEGER);	(* без фиксапа: поле imm64 *)
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 8 <= CodeMax));
			Formal.Ensures(pc = Formal.OldInt(pc) + 8);
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		GenDbl(x.offset); GenDbl(0)
	END GenLinked8;

	PROCEDURE CheckConst (VAR x: Item; VAR s: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Ensures(((x.obj = NIL) = Formal.OldBool(x.obj = NIL)) & (x.form = Formal.OldInt(x.form))) END;
		IF (x.form > Int8) & (x.offset >= -128) & (x.offset < 128) & (x.obj = NIL) THEN s := 2
		ELSE s := 0
		END 
	END CheckConst;
	
	PROCEDURE GenConst (VAR x: Item; short: BOOLEAN);
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 8 <= CodeMax) & (x.form >= 0) & (x.form < 32));
			Formal.Ensures((pc > Formal.OldInt(pc)) & (pc <= Formal.OldInt(pc) + 8));
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		IF x.obj # NIL THEN
			IF x.form IN {Int64, Pointer, ProcTyp} THEN GenLinked8(x, absolute)
			ELSE GenLinked(x, absolute)
			END
		ELSIF x.form <= Int8 THEN GenByte(x.offset)
		ELSIF short & (x.offset >= -128) & (x.offset < 128) THEN GenByte(x.offset)
		ELSIF x.form IN {Int16, Char16} THEN GenWord(x.offset)
		ELSIF x.form IN {Int64, Pointer, ProcTyp} THEN GenDbl(x.offset); GenDbl(x.scale)	(* imm64: lo=offset, hi=scale *)
		ELSE GenDbl(x.offset)
		END
	END GenConst;

	PROCEDURE GenConst32 (VAR x: Item; short: BOOLEAN);
	(* ALU/push/test immediate: x86-64 takes at most imm32 (sign-extended);
	   64-bit address constants are not encodable and must not reach here *)
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 4 <= CodeMax) & (x.form >= 0) & (x.form < 32) & (x.obj = NIL));
			Formal.Ensures((pc > Formal.OldInt(pc)) & (pc <= Formal.OldInt(pc) + 4));
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		ASSERT(x.obj = NIL);
		IF x.form <= Int8 THEN GenByte(x.offset)
		ELSIF short & (x.offset >= -128) & (x.offset < 128) THEN GenByte(x.offset)
		ELSIF x.form IN {Int16, Char16} THEN GenWord(x.offset)
		ELSE GenDbl(x.offset)
		END
	END GenConst32;
	
	PROCEDURE GenCExt (code: INTEGER; VAR x: Item);
		VAR disp, mod, base, scale: INTEGER; k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((pc >= 0) & (pc + 6 <= CodeMax) & (code MOD 8 = 0) & (code >= 0) & (code < 64)
				& ((x.mode = Reg) OR (x.mode = Ind) OR (x.mode = Abs) OR (x.mode = Stk))
				& (x.reg >= 0) & (x.reg < 8) & (x.index >= 0) & (x.index < 8)
				& ((x.scale = 0) OR (x.scale = 1) OR (x.scale = 2) OR (x.scale = 4) OR (x.scale = 8)));
			Formal.Ensures(pc > Formal.OldInt(pc));
			Formal.Ensures(pc <= Formal.OldInt(pc) + 6);
			Formal.Ensures(x.mode = Formal.OldInt(x.mode));
			(* ModRM: поле reg = code, операнд в памяти (mod # 3), если x не регистр *)
			Formal.Ensures((buf[Formal.OldInt(pc)] >= 0) & (buf[Formal.OldInt(pc)] < 256) & (buf[Formal.OldInt(pc)] DIV 8 MOD 8 = code DIV 8));
			Formal.Ensures(Formal.Implies(x.mode # Reg, buf[Formal.OldInt(pc)] DIV 64 # 3));
			Formal.Ensures(Formal.Implies((0 <= k) & (k < Formal.OldInt(pc)), buf[k] = Formal.OldInt(buf[k])))
		END;
		ASSERT(x.mode IN {Reg, Ind, Abs, Stk});
		ASSERT((code MOD 8 = 0) & (code < 64));
		disp := x.offset; base := x.reg; scale := x.scale;
		IF x.mode = Reg THEN mod := 0C0H; scale := 0
		ELSIF x.mode = Stk THEN base := SP; mod := 0; disp := 0; scale := 0
		ELSIF x.mode = Abs THEN
			IF x.obj # NIL THEN
				(* 64-bit RIP-relative: ModRM = 00 reg 101 *)
				GenByte(code + 5);
				GenLinked(x, absolute);
				ripTrail := 0;
				RETURN
			ELSIF scale = 1 THEN base := x.index; mod := 80H; scale := 0
			ELSE base := BP; mod := 0
			END
		ELSIF (disp = 0) & (base # BP) THEN mod := 0
		ELSIF (disp >= -128) & (disp < 128) THEN mod := 40H
		ELSE mod := 80H
		END;
		IF scale # 0 THEN
			GenByte(mod + code + 4); base := base + x.index * 8;
			IF scale = 8 THEN GenByte(0C0H + base);
			ELSIF scale = 4 THEN GenByte(80H + base);
			ELSIF scale = 2 THEN GenByte(40H + base);
			ELSE ASSERT(scale = 1); GenByte(base);
			END;
		ELSE
			GenByte(mod + code + base);
			IF (base = SP) & (mod <= 80H) THEN GenByte(24H) END
		END;
		IF x.mode = Abs THEN GenLinked(x, absolute)
		ELSIF mod = 80H THEN GenDbl(disp)
		ELSIF mod = 40H THEN GenByte(disp)
		END
	END GenCExt;

	PROCEDURE GenPush (VAR src: Item);
		VAR s, pc0: INTEGER;
	BEGIN
		IF Formal.check THEN
			Formal.Requires((pc >= 0) & (pc + 20 <= CodeMax));
			(* DevCPLamd64.Init *)
			Formal.Requires((Size[Int8] = 1) & (Size[Int16] = 2) & (Size[Int32] = 4) & (Size[Real32] = -4) & (Size[Real64] = -8)
				& (Size[Set] = 4) & (Size[String8] = 0) & (Size[NilTyp] = 8) & (Size[NoTyp] = 0) & (Size[Pointer] = 8)
				& (Size[ProcTyp] = 8) & (Size[Comp] = 0) & (Size[Char16] = 2) & (Size[String16] = 0) & (Size[Int64] = 8));
			Formal.Requires((src.form >= Int8) & (src.form <= Int64));
			Formal.Requires((src.reg >= 0) & (src.reg < 8) & (src.index >= 0) & (src.index < 8));
			Formal.Requires((src.mode = Con) OR (src.mode = Reg) OR (src.mode = Ind) OR (src.mode = Abs) OR (src.mode = Stk));
			Formal.Requires(Formal.Implies(src.mode = Reg, src.form >= Int16));
			Formal.Requires(Formal.Implies(src.mode # Reg, src.form >= Int32));
			(* из памяти кладутся 4- и 8-байтные значения (Char16, строки, записи сюда не доходят) *)
			Formal.Requires(Formal.Implies((src.mode = Ind) OR (src.mode = Abs), (ABS(Size[src.form]) = 4) OR (ABS(Size[src.form]) = 8)));
			Formal.Requires((src.scale = 0) OR (src.scale = 1) OR (src.scale = 2) OR (src.scale = 4) OR (src.scale = 8));
			(* значение из памяти: не читать за его конец (А9) *)
			Formal.Ensures(Formal.Implies((Formal.OldInt(src.mode) = Ind) OR (Formal.OldInt(src.mode) = Abs),
				MemWidth(buf, Formal.OldInt(pc)) <= ABS(Size[Formal.OldInt(src.form)])));
			(* ... и прочитать его целиком *)
			Formal.Ensures(Formal.Implies((Formal.OldInt(src.mode) = Ind) OR (Formal.OldInt(src.mode) = Abs),
				MemWidth(buf, Formal.OldInt(pc)) >= ABS(Size[Formal.OldInt(src.form)])))
		END;
		IF src.mode = Con THEN
			ASSERT(src.form >= Int32);
			IF src.obj # NIL THEN
				(* 64-bit address: no push imm64; lea r11, [rip+disp32]; push r11 *)
				ripTrail := 0;
				GenByte(4CH); GenByte(8DH); GenByte(1DH);
				GenLinked(src, absolute);
				GenByte(41H); GenByte(53H)
			ELSIF (src.form = Int64) & ~((src.scale = 0) & (src.offset >= 0) OR (src.scale = -1) & (src.offset < 0)) THEN
				(* push imm64 нет: mov r11, imm64; push r11 *)
				GenByte(49H); GenByte(0BBH); GenConst(src, FALSE);
				GenByte(41H); GenByte(53H)
			ELSE
				CheckConst(src, s); GenByte(68H + s); GenConst32(src, TRUE)
			END
		ELSIF src.mode = Reg THEN
			ASSERT((src.form >= Int16) OR (src.reg < 4));
			GenByte(48H); GenByte(50H + src.reg)
		ELSE
			ASSERT(src.form >= Int32);
			IF Size[src.form] >= 8 THEN GenByte(REXW); GenByte(0FFH); GenCExt(30H, src)
			ELSIF src.mode = Stk THEN GenByte(0FFH); GenCExt(30H, src)
			ELSE
				(* push m64 читает 8 байт: у 4-байтного значения в конце
				   отображённой памяти это трап 203. mov r11d, m32; push r11 *)
				GenByte(44H); GenByte(8BH); GenCExt(18H, src);
				GenByte(41H); GenByte(53H)
			END
		END
	END GenPush;

END CodegenPushFix.
