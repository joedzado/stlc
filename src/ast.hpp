#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace swift2ftlc {

struct Expr;
struct Stmt;
struct Decl;
struct TypeRef;

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
using DeclPtr = std::unique_ptr<Decl>;
using TypeRefPtr = std::unique_ptr<TypeRef>;

struct TypeRef {
    enum class Kind : std::uint8_t {
        Named,       // Foo, A.B<T, U>
        Optional,    // T?
        ImplicitOpt, // T!
        Array,       // [T]
        Dict,        // [K: V]
        Tuple,       // (A, b: B)
        Function,    // (A, B) async throws -> C
        Existential, // any P / some P
        Composition, // A & B
        Metatype,    // T.Type / T.Protocol
        Pack,        // repeat each T
    };

    std::string name;                  // Named, Existential ("any"/"some"), Metatype ("Type"/"Protocol")
    std::vector<TypeRefPtr> args;      // generic args, tuple elems, func param types, composition
    std::vector<std::string> labels;   // tuple labels
    TypeRefPtr inner;                  // Optional, Array, Existential, Metatype, Dict key
    TypeRefPtr value_type;             // Dict value, Function return type
    Kind kind = Kind::Named;
    bool is_async = false;
    bool is_throws = false;
    bool is_inout = false;
    bool is_variadic = false;
    bool is_escaping = false;
};

struct Attribute {
    std::string name;
    std::string raw_args;
};

struct GenericParam {
    std::string name;
    TypeRefPtr constraint;
};

struct Param {
    std::string label;     // external label ("_" if none, or same as name)
    std::string name;      // internal name
    TypeRefPtr type;
    bool is_inout = false;
    bool is_variadic = false;
    ExprPtr default_val;
};

struct StringPart {
    bool is_expr = false;
    std::string text;
    ExprPtr expr;
};

struct CallArg {
    std::string label;
    ExprPtr value;
};

struct ClosureParam {
    std::string name;
    TypeRefPtr type;
};

struct SwitchCase {
    bool is_default = false;
    bool has_let_binding = false;
    std::vector<ExprPtr> patterns;
    ExprPtr where_expr;
    std::vector<StmtPtr> stmts;
};

struct CatchClause {
    ExprPtr pattern;
    ExprPtr where_expr;
    std::vector<std::string> bindings;
    std::vector<StmtPtr> body;
};

struct ConditionItem {
    enum class Kind : std::uint8_t {
        Expr,
        OptionalBinding, // let/var name = expr
        CaseBinding,     // case pat = expr
        Availability,    // #available(...) / #unavailable(...)
    };
    Kind kind = Kind::Expr;
    bool is_let = true;
    std::string binding_name;
    std::string case_name;
    std::vector<std::string> case_bindings;
    TypeRefPtr binding_type;
    ExprPtr expr;
};

struct Expr {
    enum class Kind : std::uint8_t {
        Ident,
        IntLit,
        FloatLit,
        BoolLit,
        NilLit,
        RegexLit,
        StringLit,
        ArrayLit,
        DictLit,
        Tuple,
        Member,
        OptionalChain, // base?
        ForceUnwrap,   // base!
        Call,
        Subscript,
        Unary,
        Binary,
        Ternary,
        Cast,          // as, as?, as!, is
        Try,           // try, try?, try!
        Await,
        Closure,
        IfExpr,
        SwitchExpr,
        KeyPath,
        Macro,
    };

    std::string text;                      // Ident, IntLit, FloatLit, RegexLit, Unary/Binary/Cast/Try op, Member name, KeyPath, Macro name
    std::vector<StringPart> string_parts;  // StringLit
    std::vector<ExprPtr> elements;         // ArrayLit
    std::vector<std::pair<ExprPtr, ExprPtr>> dict_entries; // DictLit
    std::vector<CallArg> args;             // Call, Subscript, Tuple, Macro

    ExprPtr lhs;                           // Binary, Unary, Member base, Call callee, Subscript base, Cast, Try, Await, OptionalChain, ForceUnwrap, Ternary cond, SwitchExpr subject
    ExprPtr rhs;                           // Binary, Ternary then
    ExprPtr third;                         // Ternary else

    TypeRefPtr type_ref;                   // Cast target, Closure ret_type
    std::vector<TypeRefPtr> type_args;     // Explicit generic specialization `Foo<Bar>`

    // Closure
    std::vector<ClosureParam> closure_params;
    std::vector<std::pair<std::string, ExprPtr>> closure_captures;
    std::vector<StmtPtr> closure_stmts;

    // IfExpr / SwitchExpr
    std::vector<ConditionItem> conditions;
    std::vector<StmtPtr> then_stmts;
    std::vector<StmtPtr> else_stmts;
    ExprPtr else_if;
    std::vector<SwitchCase> switch_cases;

    std::uint32_t line = 0;
    Kind kind = Kind::Ident;
    bool bool_val = false;
    bool is_postfix = false;
};

struct IfConfigBranch {
    std::string condition; // e.g. "DEBUG", "!os(Linux)", empty for #else
    std::vector<DeclPtr> decls;
    std::vector<StmtPtr> stmts;
};

struct Stmt {
    enum class Kind : std::uint8_t {
        Block,
        Decl,
        Expr,
        Return,
        Throw,
        Break,
        Continue,
        Fallthrough,
        Defer,
        If,
        Guard,
        ForIn,
        While,
        RepeatWhile,
        Switch,
        DoCatch,
        IfConfig,
        Labeled,
    };

    Kind kind = Kind::Expr;
    std::uint32_t line = 0;

    std::vector<StmtPtr> stmts;       // Block, Defer, then_block, else_block, loop body, do body
    std::vector<StmtPtr> else_stmts;  // If else block, Guard else block
    StmtPtr sub_stmt;                 // If else-if, Labeled inner stmt
    DeclPtr decl;                     // DeclStmt
    ExprPtr expr;                     // Expr, Return, Throw, ForIn seq, RepeatWhile cond, Switch subject
    ExprPtr pattern_expr;             // ForIn pattern
    TypeRefPtr cast_type;             // ForIn `for case let x as T in ...`
    ExprPtr where_expr;               // ForIn where
    std::string label;                // Break, Continue, Labeled, ForIn var name
    std::string for_case_name;        // ForIn `for case let .Case(...) in ...`
    bool is_for_optional = false;     // ForIn `for case let x? in ...`
    std::vector<ConditionItem> conditions; // If, Guard, While
    std::vector<SwitchCase> cases;    // Switch
    std::vector<CatchClause> catches; // DoCatch
    std::vector<IfConfigBranch> if_config_branches; // IfConfig
};

struct VarBinding {
    std::string name;
    TypeRefPtr type;
    ExprPtr init;
    std::vector<StmtPtr> getter_body;
    std::vector<StmtPtr> setter_body;
    std::string setter_param;
    bool has_getter = false;
    bool has_setter = false;
};

struct EnumCaseItem {
    std::string name;
    std::vector<Param> associated;
    ExprPtr raw_value;
};

struct Decl {
    enum class Kind : std::uint8_t {
        Import,
        Struct,
        Class,
        Actor,
        Enum,
        Protocol,
        Extension,
        Func,
        Init,
        Deinit,
        Subscript,
        Var,
        EnumCase,
        TypeAlias,
        AssociatedType,
        Operator,
        PrecedenceGroup,
        IfConfig,
        Macro,
        MacroExpansion,
    };

    std::vector<Attribute> attrs;
    std::vector<std::string> modifiers; // public, private, static, final, mutating, etc.
    std::string name;                   // type name, func name, import path, typealias name, etc.
    std::string failable;               // Init: "", "?", "!"
    std::vector<GenericParam> generic_params;
    std::vector<std::pair<std::string, TypeRefPtr>> where_eq; // `where T == U`
    std::vector<TypeRefPtr> inheritance; // Struct/Class/Enum/Protocol/Extension conformances
    std::vector<Param> params;           // Func, Init, Subscript
    TypeRefPtr ret_type;                 // Func, Subscript, TypeAlias
    std::vector<DeclPtr> members;        // Struct/Class/Actor/Enum/Protocol/Extension
    std::vector<StmtPtr> body;           // Func, Init, Deinit, Subscript
    std::vector<VarBinding> bindings;    // VarDecl
    std::vector<EnumCaseItem> enum_cases;// EnumCase
    std::vector<IfConfigBranch> if_config_branches; // IfConfig

    std::uint32_t line = 0;
    Kind kind = Kind::Import;
    bool is_let = false;                // VarDecl
    bool is_static = false;             // Func, Var, Subscript
    bool is_class_member = false;
    bool is_mutating = false;
    bool is_async = false;
    bool is_throws = false;
    bool is_indirect = false;
    bool has_body = false;
};

struct SourceFile {
    std::string path;
    std::vector<DeclPtr> decls;
    std::vector<StmtPtr> top_level_stmts;
};

}  // namespace swift2ftlc
