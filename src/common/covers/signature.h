#pragma once
#include "../compat/code_signature.h"

struct CoverSignature {
    const char *symbol;
    nfx::CodeSignature code;
    const nfx::LocalBlock *block;
    const CoverSignature *alternate;
};
