// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
namespace dh {
inline QString authorizationError(int code,bool interactive) {
    switch(code) {
    case 0:return {};
    case 1:return "Authorization denied";
    case 2:return interactive?"Authentication agent unavailable":"Authorization required";
    case 3:return "Authentication cancelled";
    default:return "Authorization service error";
    }
}
}
