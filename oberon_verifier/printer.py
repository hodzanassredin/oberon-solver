"""Pretty-printer for the supported Oberon-07 subset.

The printer is used by the runtime-assert instrumentation preprocessor.  It is
deliberately conservative: ordinary comments are not preserved (the AST does
not contain them), while contract annotation blocks are printed verbatim.
Expressions are fully parenthesised so that re-parsing the generated source is
unambiguous.
"""

from __future__ import annotations

from .errors import VerifierError
from .oberon_ast import (
    NilLit,
    Assert,
    Assign,
    BinOp,
    BoolLit,
    CallExpr,
    CallStmt,
    Case,
    CharLit,
    ConstDecl,
    Expr,
    Field,
    For,
    Ident,
    If,
    Index,
    IntLit,
    Module,
    NamedTypeExpr,
    OldExpr,
    QuantExpr,
    PointerTypeExpr,
    ProcDecl,
    RecordTypeExpr,
    Repeat,
    ResultExpr,
    Return,
    Stmt,
    StrLit,
    TypeDecl,
    TypeExpr,
    UnOp,
    VarDecl,
    While,
    TypeGuard,
    Deref,
)


def expr_to_source(expr: Expr) -> str:
    if isinstance(expr, IntLit):
        return f"({expr.value})" if expr.value < 0 else str(expr.value)
    if isinstance(expr, BoolLit):
        return "TRUE" if expr.value else "FALSE"
    if isinstance(expr, CharLit):
        return f"0{expr.value:X}X"
    if isinstance(expr, StrLit):
        return f'"{expr.value}"'
    if isinstance(expr, Ident):
        return expr.name
    if isinstance(expr, NilLit):
        return "NIL"
    if isinstance(expr, Field):
        return f"{expr_to_source(expr.base)}.{expr.name}"
    if isinstance(expr, Index):
        return f"{expr_to_source(expr.base)}[{expr_to_source(expr.index)}]"
    if isinstance(expr, TypeGuard):
        return f"{expr_to_source(expr.base)}({expr.type_name})"
    if isinstance(expr, Deref):
        return f"{expr_to_source(expr.base)}^"
    if isinstance(expr, CallExpr):
        args = ", ".join(expr_to_source(arg) for arg in expr.args)
        return f"{expr_to_source(expr.callee)}({args})"
    if isinstance(expr, BinOp):
        if expr.op == "->":
            return (
                f"(~({expr_to_source(expr.left)}) OR "
                f"({expr_to_source(expr.right)}))"
            )
        return f"({expr_to_source(expr.left)} {expr.op} {expr_to_source(expr.right)})"
    if isinstance(expr, UnOp):
        return f"({expr.op}({expr_to_source(expr.operand)}))"
    if isinstance(expr, QuantExpr):
        kind = "FORALL" if expr.kind == "forall" else "EXISTS"
        return (
            f"({kind} {', '.join(expr.vars)}: {expr_to_source(expr.domain)} -> "
            f"{expr_to_source(expr.body)})"
        )
    if isinstance(expr, OldExpr):
        raise VerifierError("old is only allowed in specification annotations")
    if isinstance(expr, ResultExpr):
        raise VerifierError("result is only allowed in specification annotations")
    raise TypeError(f"cannot print expression {expr!r}")


def type_to_source(texpr: TypeExpr) -> str:
    if isinstance(texpr, NamedTypeExpr):
        return texpr.name
    if isinstance(texpr, PointerTypeExpr):
        return f"POINTER TO {type_to_source(texpr.target)}"
    if isinstance(texpr, RecordTypeExpr):
        lines: list[str] = []
        if texpr.base is None:
            lines.append("RECORD")
        else:
            lines.append(f"RECORD ({texpr.base})")
        for idx, field in enumerate(texpr.fields):
            exported = "*" if field.exported else ""
            # Oberon-07 FieldListSequence: ';' separates, no trailing ';'.
            sep = ";" if idx < len(texpr.fields) - 1 else ""
            lines.append(
                f"  {field.name}{exported}: {type_to_source(field.type_expr)}{sep}"
            )
        lines.append("END")
        return "\n".join(lines)
    # ArrayTypeExpr is imported lazily to keep the printer imports readable.
    from .oberon_ast import ArrayTypeExpr, ProcTypeExpr

    if isinstance(texpr, ProcTypeExpr):
        text = "PROCEDURE"
        if texpr.params or texpr.return_type is not None:
            params = [
                f"{'VAR ' if p.by_var else ''}{p.name}: {type_to_source(p.type_expr)}" for p in texpr.params
            ]
            text += " (" + "; ".join(params) + ")"
        if texpr.return_type is not None:
            text += ": " + type_to_source(texpr.return_type)
        return text

    if isinstance(texpr, ArrayTypeExpr):
        if any(length is None for length in texpr.lengths):
            return f"ARRAY OF {type_to_source(texpr.elem)}"
        lengths = ", ".join(expr_to_source(length) for length in texpr.lengths)
        return f"ARRAY {lengths} OF {type_to_source(texpr.elem)}"
    raise TypeError(f"cannot print type expression {texpr!r}")


def _loop_annotation_lines(annotation, indent: str) -> list[str]:
    if annotation is None:
        return []
    clauses: list[str] = []
    if annotation.variant is not None:
        clauses.append(f"decreases: {expr_to_source(annotation.variant)}")
    for inv in annotation.invariants:
        clauses.append(f"invariant: {expr_to_source(inv)}")
    if not clauses:
        return []
    lines = [f"{indent}(*@ {clauses[0]}"]
    lines.extend(f"{indent}    {clause}" for clause in clauses[1:])
    lines[-1] += " *)"
    return lines


def _stmt_lines(stmts: list[Stmt], indent: str) -> list[str]:
    lines: list[str] = []
    for stmt in stmts:
        lines.extend(_stmt_to_lines(stmt, indent))
    return lines


def _stmt_to_lines(stmt: Stmt, indent: str) -> list[str]:
    if isinstance(stmt, Assign):
        return [
            f"{indent}{expr_to_source(stmt.target)} := {expr_to_source(stmt.value)};"
        ]
    if isinstance(stmt, CallStmt):
        callee = expr_to_source(stmt.callee)
        if stmt.args:
            args = ", ".join(expr_to_source(arg) for arg in stmt.args)
            return [f"{indent}{callee}({args});"]
        return [f"{indent}{callee};"]
    if isinstance(stmt, Assert):
        # Oberon-07 ASSERT has one argument; the role tag is a comment.
        tag = f" (*@ {stmt.tag} *)" if stmt.tag else ""
        return [f"{indent}ASSERT({expr_to_source(stmt.cond)}){tag};"]
    if isinstance(stmt, If):
        lines = [f"{indent}IF {expr_to_source(stmt.branches[0][0])} THEN"]
        lines.extend(_stmt_lines(stmt.branches[0][1], indent + "  "))
        for cond, body in stmt.branches[1:]:
            lines.append(f"{indent}ELSIF {expr_to_source(cond)} THEN")
            lines.extend(_stmt_lines(body, indent + "  "))
        if stmt.else_body:
            lines.append(f"{indent}ELSE")
            lines.extend(_stmt_lines(stmt.else_body, indent + "  "))
        lines.append(f"{indent}END;")
        return lines
    if isinstance(stmt, While):
        lines = [f"{indent}WHILE {expr_to_source(stmt.cond)} DO"]
        lines.extend(_loop_annotation_lines(stmt.loop_annotation, indent + "  "))
        lines.extend(_stmt_lines(stmt.body, indent + "  "))
        lines.append(f"{indent}END;")
        return lines
    if isinstance(stmt, Case):
        lines = [f"{indent}CASE {expr_to_source(stmt.expr)} OF"]
        for idx, branch in enumerate(stmt.branches):
            labels = []
            for label in branch.labels:
                if label.end is None:
                    labels.append(expr_to_source(label.start))
                else:
                    labels.append(
                        f"{expr_to_source(label.start)}..{expr_to_source(label.end)}"
                    )
            prefix = "| " if idx > 0 else ""
            lines.append(f"{indent}  {prefix}{', '.join(labels)}:")
            lines.extend(_stmt_lines(branch.body, indent + "    "))
        if stmt.has_else:
            lines.append(f"{indent}ELSE")
            lines.extend(_stmt_lines(stmt.else_body, indent + "  "))
        lines.append(f"{indent}END;")
        return lines
    if isinstance(stmt, For):
        header = (
            f"{indent}FOR {stmt.var.name} := {expr_to_source(stmt.start)} "
            f"TO {expr_to_source(stmt.end)}"
        )
        if stmt.step is not None:
            header += f" BY {expr_to_source(stmt.step)}"
        lines = [header + " DO"]
        lines.extend(_stmt_lines(stmt.body, indent + "  "))
        lines.append(f"{indent}END;")
        return lines
    if isinstance(stmt, Repeat):
        lines = [f"{indent}REPEAT"]
        lines.extend(_loop_annotation_lines(stmt.loop_annotation, indent + "  "))
        lines.extend(_stmt_lines(stmt.body, indent + "  "))
        lines.append(f"{indent}UNTIL {expr_to_source(stmt.cond)};")
        return lines
    if isinstance(stmt, Return):
        # Only valid as the final element of a function body; see _proc_lines.
        raise TypeError("RETURN may only appear at the end of a function body")
    raise TypeError(f"cannot print statement {stmt!r}")


def _decls_lines(
    consts: list[ConstDecl],
    types: list[TypeDecl],
    vars_: list[VarDecl],
) -> list[str]:
    lines: list[str] = []
    if consts:
        lines.append("CONST")
        for decl in consts:
            exported = "*" if decl.exported else ""
            lines.append(
                f"  {decl.name}{exported} = {expr_to_source(decl.expr)};"
            )
    if types:
        lines.append("TYPE")
        for decl in types:
            for annotation in decl.annotations:
                lines.append(f"  (*@{annotation.content}*)")
            exported = "*" if decl.exported else ""
            lines.append(
                f"  {decl.name}{exported} = {type_to_source(decl.type_expr)};"
            )
    if vars_:
        lines.append("VAR")
        for decl in vars_:
            exported = "*" if decl.exported else ""
            lines.append(
                f"  {decl.name}{exported}: {type_to_source(decl.type_expr)};"
            )
    return lines


def _proc_lines(proc: ProcDecl) -> list[str]:
    lines: list[str] = []
    for annotation in proc.annotations:
        lines.append(f"(*@{annotation.content}*)")
    header = "PROCEDURE "
    header += proc.name
    if proc.exported:
        header += "*"
    if proc.params:
        params = []
        for param in proc.params:
            by_var = "VAR " if param.by_var else ""
            params.append(
                f"{by_var}{param.name}: {type_to_source(param.type_expr)}"
            )
        header += "(" + "; ".join(params) + ")"
    if proc.return_type is not None:
        header += ": " + type_to_source(proc.return_type)
    header += ";"
    lines.append(header)
    lines.extend(_decls_lines(proc.consts, proc.types, proc.vars))
    body = list(proc.body)
    final_return = body.pop() if body and isinstance(body[-1], Return) else None
    if body:
        lines.append("BEGIN")
        lines.extend(_stmt_lines(body, "  "))
    if final_return is not None:
        lines.append(f"  RETURN {expr_to_source(final_return.value)}")
    lines.append(f"END {proc.name};")
    return lines


def module_to_source(module: Module) -> str:
    lines = [f"MODULE {module.name};"]
    for import_name in module.imports:
        lines.append(f"IMPORT {import_name};")
    for annotation in module.annotations:
        lines.append(f"(*@{annotation.content}*)")
    lines.extend(_decls_lines(module.consts, module.types, module.vars))
    for proc in module.procs:
        lines.extend(_proc_lines(proc))
    lines.append("BEGIN")
    lines.extend(_stmt_lines(module.body, "  "))
    lines.append(f"END {module.name}.")
    return "\n".join(lines) + "\n"


__all__ = [
    "expr_to_source",
    "type_to_source",
    "module_to_source",
]
