#pragma once
#include <QString>
#include "Dialect.h"

namespace Templates {
// Hello-world starter for a dialect, matching the current host OS.
QString hello(Dialect d, Target t);
}
