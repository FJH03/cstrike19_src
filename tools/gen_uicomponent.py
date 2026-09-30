#!/usr/bin/env python3
"""
Generate a Panorama UI component trio (.h / .functions.inc / .cpp) from the
official build 730 API spec extracted from client_panorama.dll.

Source of truth: _official_api_730/api_spec.json (see _official_api_730/SPEC_INDEX.md).

Usage:
    python tools/gen_uicomponent.py --api InventoryAPI \
        --spec _official_api_730/api_spec.json \
        --out src/game/client/cstrike15/uicomponents

Generated bodies are placeholders ([TODO RE]); real behaviour must be ported from
the official implementation (impl/*.c) or reverse-engineered.
"""

import argparse
import json
import os
import re

RET_MAP = {
    "Void": "void",
    "Bool": "bool",
    "Int8": "int8",
    "Uint8": "uint8",
    "Int16": "int16",
    "Uint16": "uint16",
    "Int32": "int",
    "Uint32": "uint32",
    "Int64": "int64",
    "Uint64": "uint64",
    "Float": "float",
    "Double": "double",
    "ConstString": "const char *",
    "UtlString": "CUtlString",
    "PanoramaSymbol": "panorama::CPanoramaSymbol",
}

RAW_TYPES = {"RawV8Args", "Unknown", None, ""}


def class_to_js_name(class_name: str) -> str:
    return class_name.replace("CUiComponent_", "")


def file_stem(js_name: str) -> str:
    return "uicomponent_" + js_name.lower()


def is_raw(method: dict) -> bool:
    if method.get("ret") in RAW_TYPES:
        return True
    return any(p in RAW_TYPES for p in (method.get("params") or []))


def typed_decl(method: dict) -> str:
    ret = RET_MAP.get(method["ret"], "void")
    params = ", ".join(
        "%s arg%d" % (RET_MAP.get(p, "int"), i)
        for i, p in enumerate(method.get("params") or [])
    )
    if not params:
        params = ""
    return "%s %s( %s );" % (ret, method["name"], params)


def raw_decl(method: dict) -> str:
    return "void %s( const v8::FunctionCallbackInfo< v8::Value > &args );" % method["name"]


def raw_default_body(name: str, class_name: str) -> str:
    """Pick a plausible JS default from the function name."""
    is_bool = re.match(r"^(Is|Has|Should|Can|Are|Was|Did)", name)
    is_object = re.search(r"(JSO|Object|Config|Settings|Stats|Data|Kv|KV)", name)
    is_string = re.search(
        r"(Name|Desc|String|Tag|Title|Url|URL|Icon|Image|Category|Type|Rarity|Color|Token|Key|Display|Flair)",
        name,
    )

    if is_bool:
        setter = "v8::Boolean::New( args.GetIsolate(), false )"
    elif is_object:
        setter = "v8::Object::New( args.GetIsolate() )"
    elif is_string:
        setter = 'v8::String::NewFromUtf8( args.GetIsolate(), "" )'
    else:
        setter = "v8::Int32::New( args.GetIsolate(), 0 )"

    return (
        "void %s::%s( const v8::FunctionCallbackInfo< v8::Value > &args )\n"
        "{\n"
        "\t// [TODO RE] placeholder return\n"
        "\targs.GetReturnValue().Set( %s );\n"
        "}\n" % (class_name, name, setter)
    )


def typed_default_body(method: dict, class_name: str) -> str:
    ret = RET_MAP.get(method["ret"], "void")
    params = ", ".join(
        "%s arg%d" % (RET_MAP.get(p, "int"), i)
        for i, p in enumerate(method.get("params") or [])
    )

    if ret == "void":
        body = "\t// [TODO RE] placeholder body\n"
    elif ret == "bool":
        body = "\treturn false; // [TODO RE]\n"
    elif ret in ("const char *",):
        body = '\treturn ""; // [TODO RE]\n'
    elif ret == "CUtlString":
        body = "\treturn CUtlString(); // [TODO RE]\n"
    elif ret == "panorama::CPanoramaSymbol":
        body = "\treturn panorama::CPanoramaSymbol(); // [TODO RE]\n"
    elif ret in ("float", "double"):
        body = "\treturn 0.0f; // [TODO RE]\n"
    else:
        body = "\treturn 0; // [TODO RE]\n"

    return "// [TODO RE]\n%s %s::%s( %s )\n{\n%s}\n" % (
        ret,
        class_name,
        method["name"],
        params,
        body,
    )


def generate(api: str, spec_path: str, out_dir: str) -> None:
    with open(spec_path, "r", encoding="utf-8") as handle:
        spec = json.load(handle)

    entry = spec["apis"].get(api)
    if not entry:
        raise SystemExit("api %s not found in %s" % (api, spec_path))

    class_name = entry["component"]
    js_name = class_to_js_name(class_name)
    stem = file_stem(js_name)
    guard = stem.upper() + "_H"
    methods = entry["methods"]

    os.makedirs(out_dir, exist_ok=True)

    header_path = os.path.join(out_dir, stem + ".h")
    inc_path = os.path.join(out_dir, stem + ".functions.inc")
    cpp_path = os.path.join(out_dir, stem + ".cpp")

    decls = []
    inc_lines = []
    bodies = []

    for method in methods:
        if is_raw(method):
            decls.append("\t" + raw_decl(method))
            inc_lines.append(
                'UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( void, %s, "" )' % method["name"]
            )
            bodies.append(raw_default_body(method["name"], class_name))
        else:
            decls.append("\t" + typed_decl(method))
            arg_names = (method.get("argnames") or "").strip()
            inc_lines.append(
                'UI_COMPONENT_FUNCTIONLIST_ELEMENT( %s, %s, "%s", "" )'
                % (method["ret"].lower(), method["name"], arg_names)
            )
            bodies.append(typed_default_body(method, class_name))

    with open(header_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(
            """//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component %s -- generated from _official_api_730/api_spec.json.
// JS global object: %s
//
// NOTE: all bodies are placeholders ([TODO RE]); see tools/gen_uicomponent.py
// and _official_api_730/SPEC_%s.md for the source data.
//
//=============================================================================//

#ifndef %s
#define %s
#ifdef _WIN32
#pragma once
#endif

#include "uicomponent_common.h"

class %s : public CUiComponentGlobalInstanceHelper< %s >
{
\tUI_COMPONENT_DECLARE_GLOBAL_INSTANCE_ONLY( %s );

public:
%s
};

#endif // %s
"""
            % (
                class_name,
                api,
                js_name,
                guard,
                guard,
                class_name,
                class_name,
                class_name,
                "\n".join(decls),
                guard,
            )
        )

    with open(inc_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(
            "//\n// UI component functions exposed to Panorama JS as %s\n"
            "// Generated from _official_api_730/api_spec.json (%d functions).\n//\n"
            % (api, len(methods))
        )
        handle.write("\n".join(inc_lines) + "\n")

    with open(cpp_path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(
            """//========= Copyright (C) Valve Corporation, All rights reserved. ============//
//
// Panorama UI component %s -- generated from _official_api_730/api_spec.json.
// JS global object: %s
//
//=============================================================================//

#include "cbase.h"

#include "%s.h"
#include "panorama/csgo_panorama_script_bindings.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

SF_COMPONENT_API_DEF_BEGIN( %s )
SF_COMPONENT_API_DEF_END( %s )

PANORAMA_COMPONENT_API_DEF_BEGIN( %s )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT( returntype, fnname, argNames, description ) PANORAMA_COMPONENT_FUNCTION_API_DEF_DOC( returntype, fnname, %s, argNames, description )
#define UI_COMPONENT_FUNCTIONLIST_ELEMENT_RAW( returntype, fnname, description ) PANORAMA_COMPONENT_FUNCTION_RAW_API_DEF_DOC( returntype, fnname, %s, description )
#include "%s.functions.inc"
PANORAMA_COMPONENT_API_DEF_END( %s )

UI_COMPONENT_API_DEF_COMMON_DOC( %s, %s, "%s" )

%s::%s()
{
}

%s::~%s()
{
}

%s
"""
            % (
                class_name,
                api,
                stem,
                class_name,
                class_name,
                class_name,
                class_name,
                class_name,
                stem,
                class_name,
                class_name,
                js_name,
                js_name + " (generated placeholders)",
                class_name,
                class_name,
                class_name,
                class_name,
                "\n".join(bodies),
            )
        )

    print("generated: %s" % header_path)
    print("generated: %s" % inc_path)
    print("generated: %s" % cpp_path)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--api", required=True, help="e.g. InventoryAPI")
    parser.add_argument(
        "--spec", default="_official_api_730/api_spec.json", help="path to api_spec.json"
    )
    parser.add_argument(
        "--out",
        default="src/game/client/cstrike15/uicomponents",
        help="output directory",
    )
    args = parser.parse_args()
    generate(args.api, args.spec, args.out)


if __name__ == "__main__":
    main()
