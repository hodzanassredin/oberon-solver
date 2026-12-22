MODULE ObvLibc ["libc.so.6"];
(** Интерфейс к libc для ObvProc: процессы, каналы, poll, сигналы.
	Только Linux x86-64 (ADR 0001): int = INTEGER, ssize_t/size_t = LONGINT. *)

	IMPORT S := SYSTEM;

	CONST
		POLLIN* = 1; POLLHUP* = 16;
		WNOHANG* = 1;
		SIGKILL* = 9; SIGPIPE* = 13;
		FSETFD* = 2; FDCLOEXEC* = 1;
		SIGIGN* = 1;
		POLLOUT* = 4;
		FSETFL* = 4; ONONBLOCK* = 2048;
		OWRONLY* = 1; OCREAT* = 64; OTRUNC* = 512;

	TYPE
		PollFd* = RECORD [untagged]
			fd*: INTEGER;
			events*, revents*: SHORTINT
		END;

	PROCEDURE [ccall] fork* (): INTEGER;
	PROCEDURE [ccall] pipe* (fds: S.ADDRESS): INTEGER;
	PROCEDURE [ccall] dup2* (old, new: INTEGER): INTEGER;
	PROCEDURE [ccall] close* (fd: INTEGER): INTEGER;
	PROCEDURE [ccall] fcntl* (fd, cmd, arg: INTEGER): INTEGER;
	PROCEDURE [ccall] execvp* (file: S.ADDRESS; argv: S.ADDRESS): INTEGER;
	PROCEDURE [ccall] read* (fd: INTEGER; buf: S.ADDRESS; n: LONGINT): LONGINT;
	PROCEDURE [ccall] write* (fd: INTEGER; buf: S.ADDRESS; n: LONGINT): LONGINT;
	PROCEDURE [ccall] waitpid* (pid: INTEGER; status: S.ADDRESS; opt: INTEGER): INTEGER;
	PROCEDURE [ccall] kill* (pid, sig: INTEGER): INTEGER;
	PROCEDURE [ccall] poll* (fds: S.ADDRESS; n: LONGINT; timeout: INTEGER): INTEGER;
	PROCEDURE [ccall] signal* (sig: INTEGER; handler: S.ADDRESS): S.ADDRESS;
	PROCEDURE [ccall] _exit* (code: INTEGER);
	PROCEDURE [ccall] setsid* (): INTEGER;
	PROCEDURE [ccall] open* (path: S.ADDRESS; flags, mode: INTEGER): INTEGER;
	PROCEDURE [ccall] rename* (old, new: S.ADDRESS): INTEGER;
	PROCEDURE [ccall] unlink* (path: S.ADDRESS): INTEGER;
	PROCEDURE [ccall] getpid* (): INTEGER;

END ObvLibc.
