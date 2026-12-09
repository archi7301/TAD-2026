#pragma once

#include "../Common/LT.h"
#include "../Common/IT.h"
#include "../Common/Out.h"

namespace Gen
{
    // Принимает таблицы после семантики и PN::Transform.
    bool Generate(const LT::LexTable& lt, const IT::IdTable& it, Out::IMAGE& img);
}