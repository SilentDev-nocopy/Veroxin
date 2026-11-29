#pragma once

#include <string>

#include "ast/ast.hpp"

namespace vx::ast {

// C ABI representation used by native.vexcfg. Veroxin source never mentions these names.
enum class AbiKind {
    Invalid,
    Void,
    Bool,
    I8,
    I16,
    I32,
    I64,
    U8,
    U16,
    U32,
    U64,
    F32,
    F64,
    Ptr,
};

inline AbiKind abiFromName(const std::string& name) {
    if (name == "void") return AbiKind::Void;
    if (name == "bool") return AbiKind::Bool;
    if (name == "i8") return AbiKind::I8;
    if (name == "i16") return AbiKind::I16;
    if (name == "i32") return AbiKind::I32;
    if (name == "i64") return AbiKind::I64;
    if (name == "u8") return AbiKind::U8;
    if (name == "u16") return AbiKind::U16;
    if (name == "u32") return AbiKind::U32;
    if (name == "u64") return AbiKind::U64;
    if (name == "f32") return AbiKind::F32;
    if (name == "f64") return AbiKind::F64;
    if (name == "ptr") return AbiKind::Ptr;
    return AbiKind::Invalid;
}

inline std::string abiName(AbiKind kind) {
    switch (kind) {
        case AbiKind::Void: return "void";
        case AbiKind::Bool: return "bool";
        case AbiKind::I8: return "i8";
        case AbiKind::I16: return "i16";
        case AbiKind::I32: return "i32";
        case AbiKind::I64: return "i64";
        case AbiKind::U8: return "u8";
        case AbiKind::U16: return "u16";
        case AbiKind::U32: return "u32";
        case AbiKind::U64: return "u64";
        case AbiKind::F32: return "f32";
        case AbiKind::F64: return "f64";
        case AbiKind::Ptr: return "ptr";
        case AbiKind::Invalid: return "";
    }
    return "";
}

inline AbiKind defaultAbi(TypeKind type) {
    switch (type) {
        case TypeKind::Int: return AbiKind::I32;
        case TypeKind::Flt: return AbiKind::F64;
        case TypeKind::Bool: return AbiKind::Bool;
        case TypeKind::Str:
        case TypeKind::Mod: return AbiKind::Ptr;
        case TypeKind::Invalid: return AbiKind::Invalid;
    }
    return AbiKind::Invalid;
}

}  // namespace vx::ast
