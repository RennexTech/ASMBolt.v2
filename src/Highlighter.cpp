#include "Highlighter.h"
#include "Theme.h"

namespace {

const char *kX86Instr =
    "mov|movzx|movsx|movsxd|movabs|lea|push|pop|add|sub|mul|imul|div|idiv|inc|dec|neg|not|and|or|xor|"
    "shl|shr|sal|sar|rol|ror|rcl|rcr|cmp|test|jmp|je|jne|jz|jnz|jg|jge|jl|jle|ja|jae|jb|jbe|js|jns|jo|jno|"
    "jp|jnp|jc|jnc|jcxz|jecxz|jrcxz|call|ret|retn|retf|leave|enter|nop|hlt|int|int3|syscall|sysenter|sysret|cpuid|rdtsc|"
    "xchg|cmpxchg|xadd|bswap|movs|movsb|movsw|movsd|movsq|stos|stosb|stosw|stosd|stosq|lods|lodsb|lodsw|lodsd|lodsq|"
    "scas|scasb|scasw|scasd|scasq|cmps|cmpsb|cmpsw|cmpsd|cmpsq|rep|repe|repne|repz|repnz|loop|loope|loopne|"
    "sete|setne|setz|setnz|setg|setge|setl|setle|seta|setae|setb|setbe|sets|setns|"
    "cmove|cmovne|cmovz|cmovnz|cmovg|cmovge|cmovl|cmovle|cmova|cmovae|cmovb|cmovbe|cmovs|cmovns|"
    "clc|stc|cmc|cld|std|cli|sti|pushf|popf|pushfq|popfq|pusha|popa|lahf|sahf|cbw|cwd|cwde|cdq|cqo|cdqe|"
    "bt|bts|btr|btc|bsf|bsr|popcnt|lzcnt|tzcnt|adc|sbb|shld|shrd|"
    "movaps|movups|movapd|movupd|movdqa|movdqu|movd|movq|movss|addss|addsd|addps|addpd|subss|subsd|subps|subpd|"
    "mulss|mulsd|mulps|mulpd|divss|divsd|divps|divpd|sqrtss|sqrtsd|cvtsi2sd|cvtsi2ss|cvttsd2si|cvttss2si|cvtss2sd|cvtsd2ss|"
    "pxor|por|pand|pandn|paddb|paddw|paddd|paddq|psubb|psubw|psubd|psubq|pcmpeqb|pcmpeqw|pcmpeqd|pmovmskb|pshufd|pshufb|"
    "punpcklbw|punpckhbw|xorps|xorpd|andps|orps|ucomiss|ucomisd|comiss|comisd|"
    "vmovaps|vmovups|vmovdqa|vmovdqu|vaddps|vaddpd|vmulps|vmulpd|vxorps|vpxor|"
    "fld|fst|fstp|fadd|fsub|fmul|fdiv|fild|fistp|fxch|fchs|fabs|fsqrt|fcom|fcomp|fldz|fld1|fwait|"
    "lock|xlat|xlatb|prefetcht0|prefetchnta|mfence|lfence|sfence|pause|ud2|endbr64";

const char *kX86Regs =
    "r(?:ax|bx|cx|dx|si|di|bp|sp|ip)|e(?:ax|bx|cx|dx|si|di|bp|sp|ip)|[abcd][xlh]|(?:si|di|bp|sp)l?|"
    "r(?:[89]|1[0-5])[dwb]?|[xyz]mm(?:[0-9]|[12][0-9]|3[01])|mm[0-7]|st(?:\\([0-7]\\)|[0-7])?|[c-gs]s|cr[0-8]|dr[0-7]|k[0-7]";

const char *kArmInstr =
    "mov|movz|movk|movn|mvn|add|sub|mul|madd|msub|sdiv|udiv|and|orr|eor|bic|lsl|lsr|asr|ror|cmp|cmn|tst|teq|"
    "ldr|ldrb|ldrh|ldrsw|ldrsb|ldrsh|ldp|str|strb|strh|stp|ldur|stur|b|bl|br|blr|bx|blx|ret|cbz|cbnz|tbz|tbnz|adr|adrp|"
    "svc|hvc|nop|csel|cset|cinc|neg|ngc|push|pop|ldm|stm|ldmia|stmia|ldmdb|stmdb|"
    "fmov|fadd|fsub|fmul|fdiv|fcmp|scvtf|fcvtzs|ubfx|sbfx|bfi|uxtb|sxtb|uxth|sxth|sxtw|uxtw|clz|rbit|rev|wfi|wfe|sev|dmb|dsb|isb|mrs|msr|udf|ldaxr|stlxr|ldxr|stxr";

const char *kArmRegs =
    "[xw](?:[0-9]|[12][0-9]|30|zr)|sp|wsp|lr|pc|fp|r(?:[0-9]|1[0-5])|[vqdsb][0-9]{1,2}";

const char *kCond = "eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al";

} // namespace

Highlighter::Highlighter(QTextDocument *doc) : QSyntaxHighlighter(doc)
{
    strFmt_.setForeground(Theme::lime);
    cmtFmt_.setForeground(Theme::comment);
    cmtFmt_.setFontItalic(true);
    rebuild();
}

void Highlighter::setDialect(Dialect d)
{
    if (d == dialect_) return;
    dialect_ = d;
    rebuild();
    rehighlight();
}

void Highlighter::addRule(const QString &pattern, const QColor &c, bool bold, bool italic, int group)
{
    Rule r;
    r.re = QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
    r.fmt.setForeground(c);
    if (bold) r.fmt.setFontWeight(QFont::DemiBold);
    if (italic) r.fmt.setFontItalic(true);
    r.group = group;
    rules_.push_back(r);
}

void Highlighter::rebuild()
{
    rules_.clear();
    const QString num = R"((?<![\w.])(?:\$[0-9a-f]+|0x[0-9a-f]+|[0-9][0-9a-f]*h|0b[01]+|[01]+b|\d+(?:\.\d+)?)(?![\w.]))";

    if (dialect_ == Dialect::C || dialect_ == Dialect::Cpp || dialect_ == Dialect::Rust) {
        commentMarks_ = {"//"};
        const bool rs = dialect_ == Dialect::Rust;
        addRule(rs ? R"(\b(?:as|async|await|break|const|continue|crate|else|enum|extern|false|fn|for|if|impl|in|let|loop|match|mod|move|mut|pub|ref|return|self|Self|static|struct|super|trait|true|type|unsafe|use|where|while|dyn)\b)"
                   : R"(\b(?:alignas|auto|break|case|catch|class|const|constexpr|continue|default|delete|do|else|enum|explicit|extern|false|for|friend|goto|if|inline|namespace|new|noexcept|nullptr|operator|override|private|protected|public|register|return|sizeof|static|static_cast|reinterpret_cast|struct|switch|template|this|throw|true|try|typedef|typename|union|using|virtual|volatile|while)\b)", Theme::violet);
        addRule(rs ? R"(\b(?:i8|i16|i32|i64|i128|isize|u8|u16|u32|u64|u128|usize|f32|f64|bool|char|str|String|Vec|Option|Result)\b)"
                   : R"(\b(?:void|bool|char|short|int|long|float|double|signed|unsigned|size_t|u?int(?:8|16|32|64)_t)\b)", Theme::cyan);
        addRule(R"(\b(?:asm|__asm__|__asm|__volatile__|global_asm)\b!?)", Theme::pink, true);
        addRule(R"(\b(?:0x[0-9a-f_]+|\d[\d_]*(?:\.\d+)?)[uUlLfF]*\b)", Theme::peach);
        addRule(R"(\b([A-Za-z_]\w*)\s*(?=\())", Theme::green, false, false, 1);
        if (!rs) addRule(R"(^\s*#\s*\w+)", Theme::pink);
        return;
    }

    switch (dialect_) {
    case Dialect::Arm: {
        commentMarks_ = {"//", "@", ";"};
        addRule(QString(R"(\b(?:%1)(?:s)?(?:\.?(?:%2))?\b)").arg(kArmInstr, kCond), Theme::violet, false, false);
        addRule(QString(R"((?<![\w.$])(?:%1)(?![\w]))").arg(kArmRegs), Theme::yellow);
        addRule(R"((?<![\w.])#?(?:0x[0-9a-f]+|\d+)(?![\w.]))", Theme::peach);
        addRule(R"(^\s*\.\w+)", Theme::cyan);
        break;
    }
    case Dialect::Gas: {
        commentMarks_ = {"#", "//"};
        addRule(QString(R"(\b(?:%1)[bwlq]?\b)").arg(kX86Instr), Theme::violet);
        addRule(QString(R"((?<![\w.$])%?(?:%1)(?![\w]))").arg(kX86Regs), Theme::yellow);
        addRule(R"((?<![\w.])\$?-?(?:0x[0-9a-f]+|\d+)(?![\w.]))", Theme::peach);
        addRule(R"(^\s*\.\w+)", Theme::cyan);
        break;
    }
    case Dialect::Masm: {
        commentMarks_ = {";"};
        addRule(QString(R"(\b(?:%1)\b)").arg(kX86Instr), Theme::violet);
        addRule(QString(R"((?<![\w.$])(?:%1)(?![\w]))").arg(kX86Regs), Theme::yellow);
        addRule(num, Theme::peach);
        addRule(R"(\b(?:proc|endp|end|segment|ends|extrn|extern|public|externdef|include|includelib|macro|endm|struct|struc|union|invoke|option|equ|textequ|ptr|offset|dup|db|dw|dd|dq|dt|byte|word|dword|qword|sbyte|sword|sdword|sqword|real4|real8|if|else|elseif|endif|while|endw|repeat|until|local|uses|frame|align|org|proto|addr|flat|stdcall|c|fastcall)\b|^\s*\.(?:model|code|data|const|stack|386|486|586|686|xmm|x64|startup|exit|data\?))", Theme::cyan);
        break;
    }
    case Dialect::Fasm: {
        commentMarks_ = {";"};
        addRule(QString(R"(\b(?:%1)\b)").arg(kX86Instr), Theme::violet);
        addRule(QString(R"((?<![\w.$])(?:%1)(?![\w]))").arg(kX86Regs), Theme::yellow);
        addRule(num, Theme::peach);
        addRule(R"(\b(?:format|entry|include|section|segment|macro|struc|db|dw|dd|dq|rb|rw|rd|rq|equ|if|else|end|invoke|cinvoke|import|library|data|code|readable|writeable|writable|executable|use16|use32|use64|org|align|times|repeat|virtual|label|rva|console|gui|dll|PE|PE64|ELF|ELF64|binary|MZ)\b)", Theme::cyan);
        addRule(R"([{}])", Theme::pink);
        break;
    }
    case Dialect::Nasm:
    default: {
        commentMarks_ = {";"};
        addRule(QString(R"(\b(?:%1)\b)").arg(kX86Instr), Theme::violet);
        addRule(QString(R"((?<![\w.$])(?:%1)(?![\w]))").arg(kX86Regs), Theme::yellow);
        addRule(num, Theme::peach);
        addRule(R"(\b(?:global|extern|section|segment|bits|default|db|dw|dd|dq|dt|resb|resw|resd|resq|equ|times|align|alignb|incbin|use16|use32|use64|absolute|struc|endstruc|istruc|iend|at|rel|byte|word|dword|qword|tword|oword|yword|ptr|short|near|far|strict|common|cpu|org)\b)", Theme::cyan);
        addRule(R"(^\s*%\w+)", Theme::pink, true);
        break;
    }
    }
    // labels (colon form)
    addRule(R"(^\s*[A-Za-z_.$@?][\w.$@?]*(?=:))", Theme::green, true);
}

void Highlighter::highlightBlock(const QString &text)
{
    for (const Rule &r : std::as_const(rules_)) {
        auto it = r.re.globalMatch(text);
        while (it.hasNext()) {
            auto m = it.next();
            setFormat(m.capturedStart(r.group), m.capturedLength(r.group), r.fmt);
        }
    }
    // strings + comments (scan so ';' inside a string isn't a comment)
    QChar q;
    int start = -1;
    const int n = text.size();
    const bool cLike = dialect_ == Dialect::C || dialect_ == Dialect::Cpp || dialect_ == Dialect::Rust;
    int from = 0;
    setCurrentBlockState(0);
    if (cLike && previousBlockState() == 1) {          // inside a /* block comment */
        const int end = text.indexOf("*/");
        if (end < 0) { setFormat(0, n, cmtFmt_); setCurrentBlockState(1); return; }
        from = end + 2;
        setFormat(0, from, cmtFmt_);
    }
    for (int i = from; i < n; ++i) {
        const QChar c = text[i];
        if (start >= 0) {
            if (c == '\\' && cLike) { ++i; continue; }
            if (c == q) { setFormat(start, i - start + 1, strFmt_); start = -1; }
            continue;
        }
        if (cLike && text.mid(i, 2) == "/*") {
            const int end = text.indexOf("*/", i + 2);
            if (end < 0) { setFormat(i, n - i, cmtFmt_); setCurrentBlockState(1); return; }
            setFormat(i, end + 2 - i, cmtFmt_);
            i = end + 1;
            continue;
        }
        if (c == '"' || (c == '\'' && dialect_ != Dialect::Rust) || c == '`') { q = c; start = i; continue; }
        for (const QString &m : std::as_const(commentMarks_)) {
            if (text.mid(i, m.size()) == m) {
                setFormat(i, n - i, cmtFmt_);
                return;
            }
        }
    }
    if (start >= 0) setFormat(start, n - start, strFmt_);
}
