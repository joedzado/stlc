#pragma once
#include "ftlc_objc.hpp"
#include <cstddef>
#include <cstdint>

using id = ::ftlc_objc::id;
using Class = ::ftlc_objc::Class;
using SEL = ::ftlc_objc::SEL;
using IMP = void*;
using Ivar = void*;
using Method = void*;
using objc_property_t = void*;
using Protocol = void;

enum objc_AssociationPolicy : std::uintptr_t {
    OBJC_ASSOCIATION_ASSIGN = 0,
    OBJC_ASSOCIATION_RETAIN_NONATOMIC = 1,
    OBJC_ASSOCIATION_COPY_NONATOMIC = 3,
    OBJC_ASSOCIATION_RETAIN = 01401,
    OBJC_ASSOCIATION_COPY = 01403
};

inline void objc_setAssociatedObject(id obj, const void* key, id value, std::uintptr_t policy) {
    ::ftlc_objc::set_associated_object(obj, key, value, policy);
}
template <typename _O, typename _V, typename _P>
requires (!std::is_same_v<std::decay_t<_O>, id> || !std::is_same_v<std::decay_t<_V>, id>)
inline void objc_setAssociatedObject(const _O&, const void*, const _V&, const _P&) {}
inline id objc_getAssociatedObject(id obj, const void* key) {
    return ::ftlc_objc::get_associated_object(obj, key);
}
inline Class objc_getClass(const char* name) { return ::ftlc_objc::get_class(name); }
inline Class objc_lookUpClass(const char* name) { return ::ftlc_objc::get_class(name); }
inline Class objc_getMetaClass(const char* name) {
    static auto fn = reinterpret_cast<Class (*)(const char*)>(::ftlc_objc::dlsym_default("objc_getMetaClass"));
    return fn ? fn(name) : nullptr;
}
inline Class object_getClass(id obj) { return ::ftlc_objc::object_get_class(obj); }
inline Class object_setClass(id obj, Class cls) {
    static auto fn = reinterpret_cast<Class (*)(id, Class)>(::ftlc_objc::dlsym_default("object_setClass"));
    return fn ? fn(obj, cls) : nullptr;
}
inline const char* object_getClassName(id obj) {
    static auto fn = reinterpret_cast<const char* (*)(id)>(::ftlc_objc::dlsym_default("object_getClassName"));
    return fn ? fn(obj) : "";
}
inline SEL sel_registerName(const char* str) { return ::ftlc_objc::sel(str); }
inline const char* class_getName(Class cls) {
    static auto fn = reinterpret_cast<const char* (*)(Class)>(::ftlc_objc::dlsym_default("class_getName"));
    return fn ? fn(cls) : "";
}
inline Class class_getSuperclass(Class cls) {
    static auto fn = reinterpret_cast<Class (*)(Class)>(::ftlc_objc::dlsym_default("class_getSuperclass"));
    return fn ? fn(cls) : nullptr;
}
inline std::size_t class_getInstanceSize(Class cls) {
    static auto fn = reinterpret_cast<std::size_t (*)(Class)>(::ftlc_objc::dlsym_default("class_getInstanceSize"));
    return (fn && cls) ? fn(cls) : 0;
}
inline Method class_getInstanceMethod(Class cls, SEL name) {
    static auto fn = reinterpret_cast<Method (*)(Class, SEL)>(::ftlc_objc::dlsym_default("class_getInstanceMethod"));
    return fn ? fn(cls, name) : nullptr;
}
inline signed char class_respondsToSelector(Class cls, SEL sel) {
    static auto fn = reinterpret_cast<signed char (*)(Class, SEL)>(::ftlc_objc::dlsym_default("class_respondsToSelector"));
    return fn ? fn(cls, sel) : 0;
}
inline signed char class_conformsToProtocol(Class cls, Protocol* proto) {
    static auto fn = reinterpret_cast<signed char (*)(Class, Protocol*)>(::ftlc_objc::dlsym_default("class_conformsToProtocol"));
    return fn ? fn(cls, proto) : 0;
}
inline const char* ivar_getTypeEncoding(Ivar ivar) {
    static auto fn = reinterpret_cast<const char* (*)(Ivar)>(::ftlc_objc::dlsym_default("ivar_getTypeEncoding"));
    return fn ? fn(ivar) : "";
}
inline Method class_getClassMethod(Class cls, SEL name) {
    static auto fn = reinterpret_cast<Method (*)(Class, SEL)>(::ftlc_objc::dlsym_default("class_getClassMethod"));
    return fn ? fn(cls, name) : nullptr;
}
inline IMP method_getImplementation(Method m) {
    static auto fn = reinterpret_cast<IMP (*)(Method)>(::ftlc_objc::dlsym_default("method_getImplementation"));
    return fn ? fn(m) : nullptr;
}
inline IMP method_setImplementation(Method m, IMP imp) {
    static auto fn = reinterpret_cast<IMP (*)(Method, IMP)>(::ftlc_objc::dlsym_default("method_setImplementation"));
    return fn ? fn(m, imp) : nullptr;
}
inline IMP class_getMethodImplementation(Class cls, SEL name) {
    static auto fn = reinterpret_cast<IMP (*)(Class, SEL)>(::ftlc_objc::dlsym_default("class_getMethodImplementation"));
    return fn ? fn(cls, name) : nullptr;
}
inline const char* method_getTypeEncoding(Method m) {
    static auto fn = reinterpret_cast<const char* (*)(Method)>(::ftlc_objc::dlsym_default("method_getTypeEncoding"));
    return fn ? fn(m) : "";
}
inline void method_exchangeImplementations(Method m1, Method m2) {
    static auto fn = reinterpret_cast<void (*)(Method, Method)>(::ftlc_objc::dlsym_default("method_exchangeImplementations"));
    if (fn) fn(m1, m2);
}
inline signed char class_addMethod(Class cls, SEL name, IMP imp, const char* types) {
    static auto fn = reinterpret_cast<signed char (*)(Class, SEL, IMP, const char*)>(::ftlc_objc::dlsym_default("class_addMethod"));
    return fn ? fn(cls, name, imp, types) : 0;
}
inline IMP class_replaceMethod(Class cls, SEL name, IMP imp, const char* types) {
    static auto fn = reinterpret_cast<IMP (*)(Class, SEL, IMP, const char*)>(::ftlc_objc::dlsym_default("class_replaceMethod"));
    return fn ? fn(cls, name, imp, types) : nullptr;
}
inline const char* sel_getName(SEL s) {
    static auto fn = reinterpret_cast<const char* (*)(SEL)>(::ftlc_objc::dlsym_default("sel_getName"));
    return fn ? fn(s) : "";
}
inline objc_property_t* class_copyPropertyList(Class cls, unsigned int* outCount) {
    static auto fn = reinterpret_cast<objc_property_t* (*)(Class, unsigned int*)>(::ftlc_objc::dlsym_default("class_copyPropertyList"));
    return fn ? fn(cls, outCount) : nullptr;
}
inline const char* property_getName(objc_property_t p) {
    static auto fn = reinterpret_cast<const char* (*)(objc_property_t)>(::ftlc_objc::dlsym_default("property_getName"));
    return fn ? fn(p) : "";
}
inline const char* property_getAttributes(objc_property_t p) {
    static auto fn = reinterpret_cast<const char* (*)(objc_property_t)>(::ftlc_objc::dlsym_default("property_getAttributes"));
    return fn ? fn(p) : "";
}
inline Method* class_copyMethodList(Class cls, unsigned int* outCount) {
    static auto fn = reinterpret_cast<Method* (*)(Class, unsigned int*)>(::ftlc_objc::dlsym_default("class_copyMethodList"));
    return fn ? fn(cls, outCount) : nullptr;
}
inline SEL method_getName(Method m) {
    static auto fn = reinterpret_cast<SEL (*)(Method)>(::ftlc_objc::dlsym_default("method_getName"));
    return fn ? fn(m) : nullptr;
}
inline Ivar* class_copyIvarList(Class cls, unsigned int* outCount) {
    static auto fn = reinterpret_cast<Ivar* (*)(Class, unsigned int*)>(::ftlc_objc::dlsym_default("class_copyIvarList"));
    return fn ? fn(cls, outCount) : nullptr;
}
inline const char* ivar_getName(Ivar v) {
    static auto fn = reinterpret_cast<const char* (*)(Ivar)>(::ftlc_objc::dlsym_default("ivar_getName"));
    return fn ? fn(v) : "";
}
inline SEL sel_getUid(const char* str) { return ::ftlc_objc::sel(str); }
inline Protocol* objc_getProtocol(const char* name) { return ::ftlc_objc::get_protocol(name); }
inline Class objc_allocateClassPair(Class super, const char* name, std::size_t extra) {
    static auto fn = reinterpret_cast<Class (*)(Class, const char*, std::size_t)>(::ftlc_objc::dlsym_default("objc_allocateClassPair"));
    return fn ? fn(super, name, extra) : nullptr;
}
inline void objc_registerClassPair(Class cls) {
    static auto fn = reinterpret_cast<void (*)(Class)>(::ftlc_objc::dlsym_default("objc_registerClassPair"));
    if (fn && cls) fn(cls);
}
inline unsigned int method_getNumberOfArguments(Method m) {
    static auto fn = reinterpret_cast<unsigned int (*)(Method)>(::ftlc_objc::dlsym_default("method_getNumberOfArguments"));
    return fn ? fn(m) : 0;
}
inline void method_getArgumentType(Method m, unsigned int idx, char* dst, std::size_t len) {
    static auto fn = reinterpret_cast<void (*)(Method, unsigned int, char*, std::size_t)>(::ftlc_objc::dlsym_default("method_getArgumentType"));
    if (fn) fn(m, idx, dst, len);
}
inline char* property_copyAttributeValue(objc_property_t p, const char* attr) {
    static auto fn = reinterpret_cast<char* (*)(objc_property_t, const char*)>(::ftlc_objc::dlsym_default("property_copyAttributeValue"));
    return fn ? fn(p, attr) : nullptr;
}
struct objc_method_description { SEL name; char* types; };
inline objc_method_description protocol_getMethodDescription(Protocol* p, SEL s, signed char isReq, signed char isInst) {
    static auto fn = reinterpret_cast<objc_method_description (*)(Protocol*, SEL, signed char, signed char)>(::ftlc_objc::dlsym_default("protocol_getMethodDescription"));
    return fn ? fn(p, s, isReq, isInst) : objc_method_description{nullptr, nullptr};
}
template <typename F>
inline IMP imp_implementationWithBlock(F&&) { return nullptr; }
inline ptrdiff_t ivar_getOffset(Ivar v) {
    static auto fn = reinterpret_cast<ptrdiff_t (*)(Ivar)>(::ftlc_objc::dlsym_default("ivar_getOffset"));
    return fn ? fn(v) : 0;
}
inline Ivar class_getInstanceVariable(Class cls, const char* name) {
    static auto fn = reinterpret_cast<Ivar (*)(Class, const char*)>(::ftlc_objc::dlsym_default("class_getInstanceVariable"));
    return fn ? fn(cls, name) : nullptr;
}
inline id object_getIvar(id obj, Ivar ivar) {
    static auto fn = reinterpret_cast<id (*)(id, Ivar)>(::ftlc_objc::dlsym_default("object_getIvar"));
    return fn ? fn(obj, ivar) : nullptr;
}
inline int objc_getClassList(Class* buffer, int bufferCount) {
    static auto fn = reinterpret_cast<int (*)(Class*, int)>(::ftlc_objc::dlsym_default("objc_getClassList"));
    return fn ? fn(buffer, bufferCount) : 0;
}
inline Class* objc_copyClassList(unsigned int* outCount) {
    static auto fn = reinterpret_cast<Class* (*)(unsigned int*)>(::ftlc_objc::dlsym_default("objc_copyClassList"));
    return fn ? fn(outCount) : nullptr;
}
inline int objc_sync_enter(id obj) {
    static auto fn = reinterpret_cast<int (*)(id)>(::ftlc_objc::dlsym_default("objc_sync_enter"));
    return fn ? fn(obj) : 0;
}
inline int objc_sync_exit(id obj) {
    static auto fn = reinterpret_cast<int (*)(id)>(::ftlc_objc::dlsym_default("objc_sync_exit"));
    return fn ? fn(obj) : 0;
}
