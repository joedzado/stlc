#pragma once
#include <cstdint>
#include "ftlc_objc.hpp"
struct sqlite3;
struct sqlite3_stmt;
struct sqlite3_context;
struct sqlite3_value;
using sqlite3_int64 = std::int64_t;
using sqlite_int64 = std::int64_t;
using sqlite3_uint64 = std::uint64_t;
using sqlite3_destructor_type = void (*)(void*);
#define SQLITE_VERSION_NUMBER 3045000
#define SQLITE_UTF8 1
#define SQLITE_OK 0
#define SQLITE_ERROR 1
#define SQLITE_BUSY 5
#define SQLITE_LOCKED 6
#define SQLITE_MISUSE 21
#define SQLITE_ROW 100
#define SQLITE_DONE 101
#define SQLITE_LIMIT_LENGTH 0
#define SQLITE_LIMIT_SQL_LENGTH 1
#define SQLITE_LIMIT_COLUMN 2
#define SQLITE_LIMIT_EXPR_DEPTH 3
#define SQLITE_LIMIT_COMPOUND_SELECT 4
#define SQLITE_LIMIT_VDBE_OP 5
#define SQLITE_LIMIT_FUNCTION_ARG 6
#define SQLITE_LIMIT_ATTACHED 7
#define SQLITE_LIMIT_LIKE_PATTERN_LENGTH 8
#define SQLITE_LIMIT_VARIABLE_NUMBER 9
#define SQLITE_LIMIT_TRIGGER_DEPTH 10
#define SQLITE_INTEGER 1
#define SQLITE_FLOAT 2
#define SQLITE_TEXT 3
#define SQLITE_BLOB 4
#define SQLITE_NULL 5
#define SQLITE_OPEN_READONLY 0x00000001
#define SQLITE_OPEN_READWRITE 0x00000002
#define SQLITE_OPEN_CREATE 0x00000004
#define SQLITE_OPEN_FULLMUTEX 0x00010000
#define SQLITE_STATIC ((sqlite3_destructor_type)0)
#define SQLITE_TRANSIENT ((sqlite3_destructor_type)-1)
namespace ftlc_sqlite {
inline void* sym(const char* name) {
    static void* lib = ::ftlc_objc::load_framework("/usr/lib/libsqlite3.dylib");
    return lib ? ::ftlc_objc::dlsym(lib, name) : ::ftlc_objc::dlsym_default(name);
}
}
inline int sqlite3_open(const char* fn, sqlite3** db) { static auto f = reinterpret_cast<int(*)(const char*, sqlite3**)>(ftlc_sqlite::sym("sqlite3_open")); return f ? f(fn, db) : 1; }
inline int sqlite3_open_v2(const char* fn, sqlite3** db, int fl, const char* vfs) { static auto f = reinterpret_cast<int(*)(const char*, sqlite3**, int, const char*)>(ftlc_sqlite::sym("sqlite3_open_v2")); return f ? f(fn, db, fl, vfs) : 1; }
inline int sqlite3_close(sqlite3* db) { static auto f = reinterpret_cast<int(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_close")); return f ? f(db) : 0; }
inline int sqlite3_close_v2(sqlite3* db) { static auto f = reinterpret_cast<int(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_close_v2")); return f ? f(db) : 0; }
inline int sqlite3_prepare_v2(sqlite3* db, const char* sql, int n, sqlite3_stmt** st, const char** tail) { static auto f = reinterpret_cast<int(*)(sqlite3*, const char*, int, sqlite3_stmt**, const char**)>(ftlc_sqlite::sym("sqlite3_prepare_v2")); return f ? f(db, sql, n, st, tail) : 1; }
inline int sqlite3_step(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_step")); return f ? f(st) : 1; }
inline int sqlite3_reset(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_reset")); return f ? f(st) : 0; }
inline int sqlite3_finalize(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_finalize")); return f ? f(st) : 0; }
inline int sqlite3_clear_bindings(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_clear_bindings")); return f ? f(st) : 0; }
inline int sqlite3_exec(sqlite3* db, const char* sql, int(*cb)(void*,int,char**,char**), void* arg, char** err) { static auto f = reinterpret_cast<int(*)(sqlite3*, const char*, int(*)(void*,int,char**,char**), void*, char**)>(ftlc_sqlite::sym("sqlite3_exec")); return f ? f(db, sql, cb, arg, err) : 1; }
inline int sqlite3_errcode(sqlite3* db) { static auto f = reinterpret_cast<int(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_errcode")); return f ? f(db) : 0; }
inline int sqlite3_extended_errcode(sqlite3* db) { static auto f = reinterpret_cast<int(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_extended_errcode")); return f ? f(db) : 0; }
inline const char* sqlite3_errmsg(sqlite3* db) { static auto f = reinterpret_cast<const char*(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_errmsg")); return f ? f(db) : ""; }
inline const char* sqlite3_libversion() { static auto f = reinterpret_cast<const char*(*)()>(ftlc_sqlite::sym("sqlite3_libversion")); return f ? f() : "3"; }
inline int sqlite3_threadsafe() { static auto f = reinterpret_cast<int(*)()>(ftlc_sqlite::sym("sqlite3_threadsafe")); return f ? f() : 1; }
inline int sqlite3_changes(sqlite3* db) { static auto f = reinterpret_cast<int(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_changes")); return f ? f(db) : 0; }
inline sqlite3_int64 sqlite3_last_insert_rowid(sqlite3* db) { static auto f = reinterpret_cast<sqlite3_int64(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_last_insert_rowid")); return f ? f(db) : 0; }
inline int sqlite3_sleep(int ms) { static auto f = reinterpret_cast<int(*)(int)>(ftlc_sqlite::sym("sqlite3_sleep")); return f ? f(ms) : 0; }
inline int sqlite3_busy_timeout(sqlite3* db, int ms) { static auto f = reinterpret_cast<int(*)(sqlite3*, int)>(ftlc_sqlite::sym("sqlite3_busy_timeout")); return f ? f(db, ms) : 0; }
inline int sqlite3_column_count(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_column_count")); return f ? f(st) : 0; }
inline const char* sqlite3_column_name(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<const char*(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_name")); return f ? f(st, i) : ""; }
inline int sqlite3_column_type(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_type")); return f ? f(st, i) : SQLITE_NULL; }
inline int sqlite3_column_int(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_int")); return f ? f(st, i) : 0; }
inline sqlite3_int64 sqlite3_column_int64(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<sqlite3_int64(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_int64")); return f ? f(st, i) : 0; }
inline double sqlite3_column_double(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<double(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_double")); return f ? f(st, i) : 0.0; }
inline const unsigned char* sqlite3_column_text(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<const unsigned char*(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_text")); return f ? f(st, i) : nullptr; }
inline ::ftlc_objc::AnyVoidPtr sqlite3_column_blob(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<const void*(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_blob")); return f ? f(st, i) : nullptr; }
inline int sqlite3_column_bytes(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_column_bytes")); return f ? f(st, i) : 0; }
inline int sqlite3_bind_null(sqlite3_stmt* st, int i) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int)>(ftlc_sqlite::sym("sqlite3_bind_null")); return f ? f(st, i) : 0; }
inline int sqlite3_bind_int(sqlite3_stmt* st, int i, int v) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int, int)>(ftlc_sqlite::sym("sqlite3_bind_int")); return f ? f(st, i, v) : 0; }
inline int sqlite3_bind_int64(sqlite3_stmt* st, int i, sqlite3_int64 v) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int, sqlite3_int64)>(ftlc_sqlite::sym("sqlite3_bind_int64")); return f ? f(st, i, v) : 0; }
inline int sqlite3_bind_double(sqlite3_stmt* st, int i, double v) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int, double)>(ftlc_sqlite::sym("sqlite3_bind_double")); return f ? f(st, i, v) : 0; }
inline int sqlite3_bind_text(sqlite3_stmt* st, int i, const char* v, int n, sqlite3_destructor_type d) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int, const char*, int, sqlite3_destructor_type)>(ftlc_sqlite::sym("sqlite3_bind_text")); return f ? f(st, i, v, n, d) : 0; }
inline int sqlite3_bind_blob(sqlite3_stmt* st, int i, const void* v, int n, sqlite3_destructor_type d) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, int, const void*, int, sqlite3_destructor_type)>(ftlc_sqlite::sym("sqlite3_bind_blob")); return f ? f(st, i, v, n, d) : 0; }
inline int sqlite3_bind_parameter_count(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_bind_parameter_count")); return f ? f(st) : 0; }
inline int sqlite3_bind_parameter_index(sqlite3_stmt* st, const char* n) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*, const char*)>(ftlc_sqlite::sym("sqlite3_bind_parameter_index")); return f ? f(st, n) : 0; }
inline void sqlite3_free(void* p) { static auto f = reinterpret_cast<void(*)(void*)>(ftlc_sqlite::sym("sqlite3_free")); if (f) f(p); }
inline void sqlite3_interrupt(sqlite3* db) { static auto f = reinterpret_cast<void(*)(sqlite3*)>(ftlc_sqlite::sym("sqlite3_interrupt")); if (f) f(db); }
inline int sqlite3_data_count(sqlite3_stmt* st) { static auto f = reinterpret_cast<int(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_data_count")); return f ? f(st) : 0; }
inline int sqlite3_busy_handler(sqlite3* db, int(*cb)(void*,int), void* arg) { static auto f = reinterpret_cast<int(*)(sqlite3*, int(*)(void*,int), void*)>(ftlc_sqlite::sym("sqlite3_busy_handler")); return f ? f(db, cb, arg) : 0; }
inline sqlite3_stmt* sqlite3_next_stmt(sqlite3* db, sqlite3_stmt* st) { static auto f = reinterpret_cast<sqlite3_stmt*(*)(sqlite3*, sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_next_stmt")); return f ? f(db, st) : nullptr; }
inline const char* sqlite3_sql(sqlite3_stmt* st) { static auto f = reinterpret_cast<const char*(*)(sqlite3_stmt*)>(ftlc_sqlite::sym("sqlite3_sql")); return f ? f(st) : ""; }
inline int sqlite3_create_function(sqlite3* db, const char* n, int nargs, int rep, void* app, void(*xFunc)(sqlite3_context*,int,sqlite3_value**), void(*xStep)(sqlite3_context*,int,sqlite3_value**), void(*xFinal)(sqlite3_context*)) {
    static auto f = reinterpret_cast<int(*)(sqlite3*, const char*, int, int, void*, void(*)(sqlite3_context*,int,sqlite3_value**), void(*)(sqlite3_context*,int,sqlite3_value**), void(*)(sqlite3_context*))>(ftlc_sqlite::sym("sqlite3_create_function"));
    return f ? f(db, n, nargs, rep, app, xFunc, xStep, xFinal) : 0;
}
inline ::ftlc_objc::AnyVoidPtr sqlite3_user_data(sqlite3_context* ctx) {
    static auto f = reinterpret_cast<void*(*)(sqlite3_context*)>(ftlc_sqlite::sym("sqlite3_user_data"));
    return f ? f(ctx) : nullptr;
}
inline void sqlite3_result_null(sqlite3_context* ctx) { static auto f = reinterpret_cast<void(*)(sqlite3_context*)>(ftlc_sqlite::sym("sqlite3_result_null")); if (f) f(ctx); }
inline void sqlite3_result_int(sqlite3_context* ctx, int v) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, int)>(ftlc_sqlite::sym("sqlite3_result_int")); if (f) f(ctx, v); }
inline void sqlite3_result_int64(sqlite3_context* ctx, sqlite3_int64 v) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, sqlite3_int64)>(ftlc_sqlite::sym("sqlite3_result_int64")); if (f) f(ctx, v); }
inline void sqlite3_result_double(sqlite3_context* ctx, double v) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, double)>(ftlc_sqlite::sym("sqlite3_result_double")); if (f) f(ctx, v); }
inline void sqlite3_result_text(sqlite3_context* ctx, const char* s, int n, sqlite3_destructor_type d) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, const char*, int, sqlite3_destructor_type)>(ftlc_sqlite::sym("sqlite3_result_text")); if (f) f(ctx, s, n, d); }
inline void sqlite3_result_blob(sqlite3_context* ctx, const void* b, int n, sqlite3_destructor_type d) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, const void*, int, sqlite3_destructor_type)>(ftlc_sqlite::sym("sqlite3_result_blob")); if (f) f(ctx, b, n, d); }
inline void sqlite3_result_error(sqlite3_context* ctx, const char* s, int n) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, const char*, int)>(ftlc_sqlite::sym("sqlite3_result_error")); if (f) f(ctx, s, n); }
inline void sqlite3_result_error_code(sqlite3_context* ctx, int code) { static auto f = reinterpret_cast<void(*)(sqlite3_context*, int)>(ftlc_sqlite::sym("sqlite3_result_error_code")); if (f) f(ctx, code); }
inline void sqlite3_result_error_toobig(sqlite3_context* ctx) { static auto f = reinterpret_cast<void(*)(sqlite3_context*)>(ftlc_sqlite::sym("sqlite3_result_error_toobig")); if (f) f(ctx); }
inline void sqlite3_result_error_nomem(sqlite3_context* ctx) { static auto f = reinterpret_cast<void(*)(sqlite3_context*)>(ftlc_sqlite::sym("sqlite3_result_error_nomem")); if (f) f(ctx); }
inline int sqlite3_value_type(sqlite3_value* v) { static auto f = reinterpret_cast<int(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_type")); return f ? f(v) : SQLITE_NULL; }
inline int sqlite3_value_int(sqlite3_value* v) { static auto f = reinterpret_cast<int(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_int")); return f ? f(v) : 0; }
inline sqlite3_int64 sqlite3_value_int64(sqlite3_value* v) { static auto f = reinterpret_cast<sqlite3_int64(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_int64")); return f ? f(v) : 0; }
inline double sqlite3_value_double(sqlite3_value* v) { static auto f = reinterpret_cast<double(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_double")); return f ? f(v) : 0.0; }
inline const unsigned char* sqlite3_value_text(sqlite3_value* v) { static auto f = reinterpret_cast<const unsigned char*(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_text")); return f ? f(v) : nullptr; }
inline ::ftlc_objc::AnyVoidPtr sqlite3_value_blob(sqlite3_value* v) { static auto f = reinterpret_cast<const void*(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_blob")); return f ? f(v) : nullptr; }
inline int sqlite3_value_bytes(sqlite3_value* v) { static auto f = reinterpret_cast<int(*)(sqlite3_value*)>(ftlc_sqlite::sym("sqlite3_value_bytes")); return f ? f(v) : 0; }
inline int sqlite3_wal_checkpoint_v2(sqlite3* db, const char* zDb, int eMode, int* pnLog, int* pnCkpt) { static auto f = reinterpret_cast<int(*)(sqlite3*, const char*, int, int*, int*)>(ftlc_sqlite::sym("sqlite3_wal_checkpoint_v2")); return f ? f(db, zDb, eMode, pnLog, pnCkpt) : 0; }
inline int sqlite3_wal_checkpoint(sqlite3* db, const char* zDb) { static auto f = reinterpret_cast<int(*)(sqlite3*, const char*)>(ftlc_sqlite::sym("sqlite3_wal_checkpoint")); return f ? f(db, zDb) : 0; }
inline int sqlite3_limit(sqlite3* db, int id, int newVal) { static auto f = reinterpret_cast<int(*)(sqlite3*, int, int)>(ftlc_sqlite::sym("sqlite3_limit")); return f ? f(db, id, newVal) : 999; }
