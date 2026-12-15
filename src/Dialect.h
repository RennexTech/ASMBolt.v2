#pragma once
#include <QString>

enum class Dialect { Auto, Nasm, Masm, Gas, Fasm, Arm, C, Cpp, Rust };
enum class Target { Win64, Win32, Linux64, Linux32 };

namespace DialectUtil {
QString name(Dialect d);
QString targetName(Target t);
bool targetIsWindows(Target t);
bool targetIs64(Target t);
bool hostIsWindows();
Target hostDefault();
bool isNativeTarget(Target t);
Dialect detect(const QString &text, const QString &path);
QString defaultExtension(Dialect d);
bool isAssembly(Dialect d);
bool isSourceFile(const QString &path);   // something that gets compiled (headers excluded)
}
