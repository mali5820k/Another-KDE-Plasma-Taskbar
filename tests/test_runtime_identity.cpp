// SPDX-License-Identifier: MIT
#include "runtime/RuntimeIdentity.hpp"

#include <QRegularExpression>
#include <cstdlib>

int main() {
    const auto first=akpt::runtime::serviceNameForPanel("panel-1");
    const auto second=akpt::runtime::serviceNameForPanel("panel-2");
    const QRegularExpression valid("^org\\.akpt\\.PanelRuntime\\.p[0-9a-f]{20}$");
    if(first==second||!valid.match(first).hasMatch()||!valid.match(second).hasMatch())return EXIT_FAILURE;
    if(first!=akpt::runtime::serviceNameForPanel("panel-1"))return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
