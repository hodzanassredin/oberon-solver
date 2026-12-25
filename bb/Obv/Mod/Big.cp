MODULE ObvBig;
(** Целые произвольной длины для проверяющих сертификаты (TASK.md 14.3 c) — доверенная база
	(TCB.md, «длинная арифметика»): ObvFarkas строит на них рациональные числа, ими пользуются
	ObvAlethe (evaluate) и ObvLemmaKernel (NormEq).

	Представление — знак и модуль: цифры по основанию 2^30 (INTEGER), младшая первой, без ведущих
	нулей; ноль — len = 0 и neg = FALSE. Значения неизменяемы: процедуры возвращают новые
	(массивы цифр могут разделяться). Промежуточные произведения цифр — в LONGINT
	((2^30 - 1)^2 + 2·2^30 < 2^63). Деление — побитовое «сдвиг-вычитание» (медленно, зато просто);
	для делителя из одной цифры — деление столбиком. Алгоритмы намеренно школьные. *)

	IMPORT ObvStr;

	CONST
		bits = 30;
		base = 40000000H;	(* 2^30 *)
		dec9 = 1000000000;

	TYPE
		Digits = POINTER TO ARRAY OF INTEGER;
		Int* = POINTER TO RECORD
			neg: BOOLEAN;
			len: INTEGER;
			d: Digits
		END;

	VAR zero-, one-: Int;

	PROCEDURE New (len: INTEGER): Int;
		VAR r: Int; i: INTEGER;
	BEGIN
		NEW(r); r.neg := FALSE; r.len := len;
		IF len < 1 THEN NEW(r.d, 1) ELSE NEW(r.d, len) END;
		FOR i := 0 TO LEN(r.d^) - 1 DO r.d[i] := 0 END;
		RETURN r
	END New;

	PROCEDURE Norm (r: Int): Int;
	BEGIN
		WHILE (r.len > 0) & (r.d[r.len - 1] = 0) DO DEC(r.len) END;
		IF r.len = 0 THEN r.neg := FALSE END;
		RETURN r
	END Norm;

	PROCEDURE^ Sub* (a, b: Int): Int;

	PROCEDURE FromLong* (x: LONGINT): Int;
		VAR r: Int;
	BEGIN
		IF x = MIN(LONGINT) THEN RETURN Sub(FromLong(x + 1), one) END;
		r := New(3); r.neg := x < 0; x := ABS(x); r.len := 0;
		WHILE x > 0 DO r.d[r.len] := SHORT(x MOD base); x := x DIV base; INC(r.len) END;
		RETURN Norm(r)
	END FromLong;

	PROCEDURE ToLong* (a: Int; OUT x: LONGINT): BOOLEAN;
	(** a в [-MAX(LONGINT), MAX(LONGINT)] (MIN(LONGINT) — нет) *)
		VAR i: INTEGER;
	BEGIN
		x := 0;
		IF (a.len > 3) OR (a.len = 3) & (a.d[2] > 7) THEN RETURN FALSE END;	(* 8·2^60 = 2^63 *)
		FOR i := a.len - 1 TO 0 BY -1 DO x := x * base + a.d[i] END;
		IF a.neg THEN x := -x END;
		RETURN TRUE
	END ToLong;

	PROCEDURE Len* (a: Int): INTEGER;
	(** число цифр по основанию 2^30 (мера размера) *)
	BEGIN
		RETURN a.len
	END Len;

	PROCEDURE Sign* (a: Int): INTEGER;
	BEGIN
		IF a.len = 0 THEN RETURN 0 ELSIF a.neg THEN RETURN -1 ELSE RETURN 1 END
	END Sign;

	PROCEDURE IsZero* (a: Int): BOOLEAN;
	BEGIN
		RETURN a.len = 0
	END IsZero;

	PROCEDURE CmpMag (a, b: Int): INTEGER;
		VAR i: INTEGER;
	BEGIN
		IF a.len # b.len THEN IF a.len < b.len THEN RETURN -1 ELSE RETURN 1 END END;
		FOR i := a.len - 1 TO 0 BY -1 DO
			IF a.d[i] # b.d[i] THEN IF a.d[i] < b.d[i] THEN RETURN -1 ELSE RETURN 1 END END
		END;
		RETURN 0
	END CmpMag;

	PROCEDURE Cmp* (a, b: Int): INTEGER;
	(** -1, 0, 1 *)
	BEGIN
		IF a.neg # b.neg THEN IF a.neg THEN RETURN -1 ELSE RETURN 1 END END;
		IF a.neg THEN RETURN CmpMag(b, a) ELSE RETURN CmpMag(a, b) END
	END Cmp;

	PROCEDURE Eq* (a, b: Int): BOOLEAN;
	BEGIN
		RETURN Cmp(a, b) = 0
	END Eq;

	PROCEDURE Neg* (a: Int): Int;
		VAR r: Int;
	BEGIN
		NEW(r); r.len := a.len; r.d := a.d; r.neg := ~a.neg & (a.len > 0);
		RETURN r
	END Neg;

	PROCEDURE Abs* (a: Int): Int;
	BEGIN
		IF a.neg THEN RETURN Neg(a) END;
		RETURN a
	END Abs;

	PROCEDURE AddMag (a, b: Int): Int;
		VAR r: Int; i: INTEGER; c: LONGINT;
	BEGIN
		IF a.len < b.len THEN r := a; a := b; b := r END;
		r := New(a.len + 1); c := 0;
		FOR i := 0 TO a.len - 1 DO
			c := c + a.d[i]; IF i < b.len THEN c := c + b.d[i] END;
			r.d[i] := SHORT(c MOD base); c := c DIV base
		END;
		r.d[a.len] := SHORT(c);
		RETURN Norm(r)
	END AddMag;

	PROCEDURE SubMag (a, b: Int): Int;
	(* |a| - |b|, |a| >= |b| *)
		VAR r: Int; i: INTEGER; c: LONGINT;
	BEGIN
		r := New(a.len); c := 0;
		FOR i := 0 TO a.len - 1 DO
			c := c + a.d[i]; IF i < b.len THEN c := c - b.d[i] END;
			IF c < 0 THEN r.d[i] := SHORT(c + base); c := -1 ELSE r.d[i] := SHORT(c); c := 0 END
		END;
		ASSERT(c = 0, 60);
		RETURN Norm(r)
	END SubMag;

	PROCEDURE Add* (a, b: Int): Int;
		VAR r: Int;
	BEGIN
		IF a.neg = b.neg THEN r := AddMag(a, b); r.neg := a.neg
		ELSIF CmpMag(a, b) >= 0 THEN r := SubMag(a, b); r.neg := a.neg
		ELSE r := SubMag(b, a); r.neg := b.neg
		END;
		RETURN Norm(r)
	END Add;

	PROCEDURE Sub* (a, b: Int): Int;
	BEGIN
		RETURN Add(a, Neg(b))
	END Sub;

	PROCEDURE Mul* (a, b: Int): Int;
		VAR r: Int; i, j: INTEGER; c: LONGINT;
	BEGIN
		IF (a.len = 0) OR (b.len = 0) THEN RETURN zero END;
		r := New(a.len + b.len);
		FOR i := 0 TO a.len - 1 DO
			c := 0;
			FOR j := 0 TO b.len - 1 DO
				c := c + r.d[i + j] + LONG(a.d[i]) * b.d[j];
				r.d[i + j] := SHORT(c MOD base); c := c DIV base
			END;
			r.d[i + b.len] := SHORT(c)	(* цифра ещё не записывалась; c <= ((B-1) + (B-1)^2 + (B-1)) DIV B = B - 1 *)
		END;
		r.neg := a.neg # b.neg;
		RETURN Norm(r)
	END Mul;

	PROCEDURE DivSmall (a: Int; v: INTEGER; OUT q: Int; OUT rem: INTEGER);
	(* |a| = q·v + rem, 0 < v < base, q >= 0 *)
		VAR i: INTEGER; c: LONGINT;
	BEGIN
		q := New(a.len); c := 0;
		FOR i := a.len - 1 TO 0 BY -1 DO
			c := c * base + a.d[i];
			q.d[i] := SHORT(c DIV v); c := c MOD v
		END;
		rem := SHORT(c); q := Norm(q)
	END DivSmall;

	PROCEDURE DivMag (a, b: Int; OUT q, r: Int);
	(* |a| = q·|b| + r, 0 <= r < |b|; |b| > 0; побитово, старший бит первым *)
		VAR i, k, j: INTEGER; c: LONGINT; t: Int;
	BEGIN
		q := New(a.len); r := New(b.len + 1); r.len := 0;
		FOR i := a.len * bits - 1 TO 0 BY -1 DO
			(* r := 2·r + бит i числа a; r < |b| до сдвига, значит r < 2|b| — влезает в b.len + 1 цифр *)
			c := ASH(a.d[i DIV bits], -(i MOD bits)) MOD 2;
			FOR k := 0 TO r.len - 1 DO
				c := c + 2 * LONG(r.d[k]); r.d[k] := SHORT(c MOD base); c := c DIV base
			END;
			IF c # 0 THEN r.d[r.len] := SHORT(c); INC(r.len) END;
			IF CmpMag(r, b) >= 0 THEN
				c := 0;
				FOR k := 0 TO r.len - 1 DO
					c := c + r.d[k]; IF k < b.len THEN c := c - b.d[k] END;
					IF c < 0 THEN r.d[k] := SHORT(c + base); c := -1 ELSE r.d[k] := SHORT(c); c := 0 END
				END;
				ASSERT(c = 0, 61);
				r := Norm(r);
				j := i MOD bits; q.d[i DIV bits] := q.d[i DIV bits] + SHORT(ASH(LONG(1), j))
			END
		END;
		q := Norm(q);
		t := New(r.len); FOR k := 0 TO r.len - 1 DO t.d[k] := r.d[k] END; r := Norm(t)
	END DivMag;

	PROCEDURE QuoRem* (a, b: Int; OUT q, r: Int);
	(** деление с усечением к нулю: a = q·b + r, |r| < |b|, знак r — знак a; b # 0 *)
		VAR rem: INTEGER;
	BEGIN
		ASSERT(b.len > 0, 20);
		IF b.len = 1 THEN DivSmall(a, b.d[0], q, rem); r := FromLong(rem)
		ELSE DivMag(a, b, q, r)
		END;
		IF (q.len > 0) & (a.neg # b.neg) THEN q := Neg(q) END;
		IF a.neg THEN r := Neg(r) END
	END QuoRem;

	PROCEDURE DivModE* (a, b: Int; OUT q, r: Int);
	(** евклидово деление (div/mod SMT-LIB): a = q·b + r, 0 <= r < |b|; b # 0 *)
	BEGIN
		QuoRem(a, b, q, r);
		IF r.neg THEN
			IF b.neg THEN q := Add(q, one); r := Sub(r, b) ELSE q := Sub(q, one); r := Add(r, b) END
		END
	END DivModE;

	PROCEDURE DivF* (a, b: Int): Int;
	(** floor(a / b); b # 0 *)
		VAR q, r: Int;
	BEGIN
		QuoRem(a, b, q, r);
		IF (r.len > 0) & (r.neg # b.neg) THEN q := Sub(q, one) END;
		RETURN q
	END DivF;

	PROCEDURE Gcd* (a, b: Int): Int;
	(** НОД(|a|, |b|) >= 0; Gcd(0, 0) = 0 *)
		VAR q, r: Int;
	BEGIN
		a := Abs(a); b := Abs(b);
		WHILE b.len > 0 DO QuoRem(a, b, q, r); a := b; b := r END;
		RETURN a
	END Gcd;

	PROCEDURE Parse* (IN s: ARRAY OF CHAR; OUT a: Int): BOOLEAN;
	(** десятичная запись: [-]цифра{цифра}; иначе FALSE *)
		VAR i, k: INTEGER; neg: BOOLEAN; chunk, p: LONGINT; ten9: Int;
	BEGIN
		a := zero; i := 0; neg := FALSE;
		IF (LEN(s) > 0) & (s[0] = "-") THEN neg := TRUE; i := 1 END;
		IF (i >= LEN(s)) OR (s[i] < "0") OR (s[i] > "9") THEN RETURN FALSE END;
		ten9 := FromLong(dec9);
		WHILE (i < LEN(s)) & (s[i] # 0X) DO
			chunk := 0; p := 1; k := 0;
			WHILE (k < 9) & (i < LEN(s)) & (s[i] # 0X) DO
				IF (s[i] < "0") OR (s[i] > "9") THEN a := zero; RETURN FALSE END;
				chunk := chunk * 10 + (ORD(s[i]) - ORD("0")); p := p * 10; INC(i); INC(k)
			END;
			a := Add(Mul(a, FromLong(p)), FromLong(chunk))
		END;
		IF neg THEN a := Neg(a) END;
		RETURN TRUE
	END Parse;

	PROCEDURE Print* (b: ObvStr.Builder; a: Int);
	(** десятичная запись a в b *)
		VAR ch: POINTER TO ARRAY OF INTEGER; n, i, k, rem: INTEGER; q: Int; s: ARRAY 10 OF CHAR;
	BEGIN
		IF a.len = 0 THEN b.Char("0"); RETURN END;
		IF a.neg THEN b.Char("-") END;
		NEW(ch, a.len * 4 DIV 3 + 2); n := 0; q := a;
		WHILE q.len > 0 DO DivSmall(q, dec9, q, rem); ch[n] := rem; INC(n) END;
		FOR i := n - 1 TO 0 BY -1 DO
			rem := ch[i];
			FOR k := 8 TO 0 BY -1 DO s[k] := CHR(ORD("0") + rem MOD 10); rem := rem DIV 10 END;
			s[9] := 0X;
			k := 0; IF i = n - 1 THEN WHILE (k < 8) & (s[k] = "0") DO INC(k) END END;
			WHILE k < 9 DO b.Char(s[k]); INC(k) END
		END
	END Print;

	PROCEDURE ToStr* (a: Int): ObvStr.Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Print(b, a); RETURN b.Done()
	END ToStr;

BEGIN
	zero := New(0); one := FromLong(1)
END ObvBig.
