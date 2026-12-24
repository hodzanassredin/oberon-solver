MODULE RecNoMeasure;
(* взаимная рекурсия без мер: в режиме контрактов — частичная корректность (обязательства завершаемости нет,
	как у цикла без Decreases); --safety — «recursion termination» UNKNOWN, не PROVED *)
	PROCEDURE^ IsOdd (n: INTEGER): BOOLEAN;
	PROCEDURE IsEven* (n: INTEGER): BOOLEAN;
	BEGIN
		IF n <= 0 THEN RETURN TRUE ELSE RETURN IsOdd(n - 1) END
	END IsEven;
	PROCEDURE IsOdd (n: INTEGER): BOOLEAN;
	BEGIN
		IF n <= 0 THEN RETURN FALSE ELSE RETURN IsEven(n - 1) END
	END IsOdd;
END RecNoMeasure.
