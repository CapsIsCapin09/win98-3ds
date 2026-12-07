#!/usr/bin/env python3
"""Generate CPUTEST.ASM: a DOS .COM program that runs a long, random but
reproducible sequence of x86 integer instructions and prints a hash of every
result (registers, defined flags, memory), plus the elapsed BIOS timer ticks.

Two uses:
  * correctness: the hash must be identical under DOSBox's interpreter
    (core=normal) and its JIT (core=dynamic). A mismatch is a JIT bug.
  * speed: the tick count is a quick benchmark (18.2 ticks per second).

Usage: gen_cputest.py [seed] [default-iterations] > CPUTEST.ASM
       nasm -f bin -o CPUTEST.COM CPUTEST.ASM
Run in DOS as "CPUTEST" or "CPUTEST <iterations>" (1..65535).
It prints the hash, the BIOS timer ticks (emulated time; tracks real time only
with cycles=max) and real elapsed seconds read from the CMOS clock, which
DOSBox maps to the host's clock.
"""
import random
import sys

SEED = int(sys.argv[1]) if len(sys.argv) > 1 else 1
ITERS = int(sys.argv[2]) if len(sys.argv) > 2 else 300
UNITS = 700  # random instruction groups in the loop body

R = random.Random(SEED)

# x86 FLAGS bits
CF, PF, AF, ZF, SF, OF = 0x001, 0x004, 0x010, 0x040, 0x080, 0x800
ARITH = CF | PF | AF | ZF | SF | OF
LOGIC = CF | PF | ZF | SF | OF  # AF undefined after logic ops

REGS = {
    32: ["eax", "ebx", "ecx", "edx"],
    16: ["ax", "bx", "cx", "dx"],
    8: ["al", "bl", "cl", "dl", "ah", "bh", "ch", "dh"],
}
SIZE_KW = {8: "byte", 16: "word", 32: "dword"}
BUF = 0xF000      # 4 KB scratch buffer, kept off the code's page
VARS = 0xE000     # seed / loop counter, also off the code's page
BUFDWORDS = 16    # first 64 bytes of BUF are used by the generated code


def reg(size, avoid=()):
    return R.choice([r for r in REGS[size] if r not in avoid])


def imm(size):
    return R.getrandbits(size)


def mem(size):
    # keep accesses inside the 64 hashed bytes; unaligned offsets included on purpose
    off = R.randrange(0, BUFDWORDS * 4 - size // 8 + 1)
    return f"{SIZE_KW[size]} [{BUF + off:#x}]"


def capture_flags(mask):
    """Fold the defined flags of the previous instruction into the hash."""
    if not mask:
        return []
    return ["pushf", "pop bp", f"and bp, {mask:#x}", "xor si, bp", "rol esi, 3"]


def hash_regs():
    return ["add esi, eax", "rol esi, 7", "xor esi, ebx", "add esi, ecx",
            "rol esi, 3", "xor esi, edx", "add edi, esi", "rol edi, 1"]


def clobber_flags():
    """An instruction that overwrites all flags, so the previous op's flags are
    dead: this makes the JIT take its 'flags not needed' fast paths."""
    return [R.choice(["add bp, 1", "xor bp, bp", "sub bp, 3", "cmp bp, 7"])]


def unit():
    size = R.choice([8, 16, 32])
    kind = R.choice(["alu", "alu", "alu_mem", "alu_imm", "shift", "shift", "rot",
                     "rcx", "incdec", "neg", "mul", "imul", "div", "idiv",
                     "ext", "setcc", "jcc", "bt", "shxd", "bswap", "xchg",
                     "lea", "movmem", "pushpop", "cbw"])
    out = []
    flags = 0
    dead = False

    if kind in ("alu", "alu_mem", "alu_imm"):
        op = R.choice(["add", "sub", "adc", "sbb", "and", "or", "xor", "cmp", "test"])
        if op in ("adc", "sbb"):
            out.append(R.choice(["stc", "clc"]))
        a = reg(size)
        if kind == "alu":
            out.append(f"{op} {a}, {reg(size)}")
        elif kind == "alu_mem":
            if op != "test" and R.random() < 0.5:
                out.append(f"{op} {mem(size)}, {a}")
            else:
                out.append(f"{op} {a}, {mem(size)}")
        else:
            out.append(f"{op} {a}, {imm(size):#x}")
        flags = ARITH if op in ("add", "sub", "adc", "sbb", "cmp") else LOGIC
        dead = op not in ("cmp", "test") and R.random() < 0.4
    elif kind in ("shift", "rot"):
        op = R.choice(["shl", "shr", "sar"]) if kind == "shift" else R.choice(["rol", "ror", "rcl", "rcr"])
        if op in ("rcl", "rcr"):
            out.append(R.choice(["stc", "clc"]))
        cnt = R.randrange(1, size)
        a = reg(size, avoid=("cl", "cx", "ecx", "ch"))
        if R.random() < 0.5:
            out.append(f"mov cl, {cnt}")
            out.append(f"{op} {a}, cl")
        else:
            out.append(f"{op} {a}, {cnt}")
        if kind == "shift":
            flags = CF | ZF | SF | PF | (OF if cnt == 1 else 0)
        else:
            flags = CF | (OF if cnt == 1 else 0)
        dead = R.random() < 0.5
    elif kind == "rcx":
        out.append(f"mov cl, {R.randrange(0, 32)}")
        out.append(f"{R.choice(['shl', 'shr', 'sar', 'rol', 'ror'])} {reg(size, avoid=('cl', 'cx', 'ecx', 'ch'))}, cl")
        flags = 0  # count may be 0 or >= size: flags not compared
    elif kind == "incdec":
        out.append(f"{R.choice(['inc', 'dec'])} {reg(size) if R.random() < 0.7 else mem(size)}")
        flags = OF | SF | ZF | AF | PF
    elif kind == "neg":
        if R.random() < 0.5:
            out.append(f"neg {reg(size)}")
            flags = ARITH
        else:
            out.append(f"not {reg(size)}")
    elif kind == "mul":
        src = R.choice(["bl", "cl", "dl", "bh"]) if size == 8 else reg(size, avoid=("ax", "eax", "dx", "edx"))
        out.append(f"{R.choice(['mul', 'imul'])} {src}")
        flags = CF | OF
    elif kind == "imul":
        if size == 8:
            size = 16
        a = reg(size)
        if R.random() < 0.5:
            out.append(f"imul {a}, {reg(size)}")
        else:
            out.append(f"imul {a}, {reg(size)}, {R.randrange(-128, 128)}")
        flags = CF | OF
    elif kind == "div":
        if size == 8:
            out += ["xor ah, ah", "or bl, 1", "div bl"]
        elif size == 16:
            out += ["xor dx, dx", "or bx, 1", "div bx"]
        else:
            out += ["xor edx, edx", "or ebx, 1", "div ebx"]
    elif kind == "idiv":
        if size == 8:
            out += ["cbw", "and bl, 0x7f", "or bl, 2", "idiv bl"]
        elif size == 16:
            out += ["cwd", "and bx, 0x7fff", "or bx, 2", "idiv bx"]
        else:
            out += ["cdq", "and ebx, 0x7fffffff", "or ebx, 2", "idiv ebx"]
    elif kind == "ext":
        dst = reg(32)
        srcsize = R.choice([8, 16])
        src = reg(srcsize) if R.random() < 0.6 else mem(srcsize)
        out.append(f"{R.choice(['movzx', 'movsx'])} {dst}, {src}")
        if R.random() < 0.5:
            out.append(f"{R.choice(['movzx', 'movsx'])} {reg(16)}, {reg(8) if R.random() < 0.6 else mem(8)}")
    elif kind == "setcc":
        out.append(f"{R.choice(['add', 'sub', 'cmp'])} {reg(size)}, {reg(size)}")
        cc = R.choice(["o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g"])
        out.append(f"set{cc} {reg(8)}")
    elif kind == "jcc":
        out.append(f"{R.choice(['add', 'sub', 'cmp', 'and', 'or'])} {reg(size)}, {reg(size)}")
        cc = R.choice(["o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g"])
        lbl = f".j{R.getrandbits(40):x}"
        out += [f"j{cc} {lbl}", f"add esi, {imm(32):#x}", "rol esi, 11", f"{lbl}:"]
    elif kind == "bt":
        if size == 8:
            size = 16
        out.append(f"{R.choice(['bt', 'bts', 'btr', 'btc'])} {reg(size)}, {R.randrange(0, size)}")
        flags = CF
    elif kind == "shxd":
        if size == 8:
            size = 16
        cnt = R.randrange(1, size)
        a = reg(size, avoid=("cl", "cx", "ecx"))
        b = reg(size, avoid=("cl", "cx", "ecx", a))
        out.append(f"{R.choice(['shld', 'shrd'])} {a}, {b}, {cnt}")
        flags = CF | ZF | SF | PF
    elif kind == "bswap":
        out.append(f"bswap {reg(32)}")
    elif kind == "xchg":
        out.append(f"xchg {reg(size)}, {reg(size) if R.random() < 0.6 else mem(size)}")
    elif kind == "lea":
        if size == 8:
            size = 32
        b, i = reg(32), reg(32)
        out.append(f"lea {reg(size)}, [{b}+{i}*{R.choice([1, 2, 4, 8])}+{R.randrange(-1000, 1000)}]")
    elif kind == "movmem":
        if R.random() < 0.5:
            out.append(f"mov {mem(size)}, {reg(size)}")
        else:
            out.append(f"mov {reg(size)}, {mem(size)}")
    elif kind == "pushpop":
        a, b = reg(16), reg(16)
        out += [f"push {a}", f"push {reg(32)}", f"pop {reg(32)}", f"pop {b}"]
    elif kind == "cbw":
        out.append(R.choice(["cbw", "cwde", "cwd", "cdq"]))

    if dead:
        out += clobber_flags()
    else:
        out += capture_flags(flags)
    out += hash_regs()
    return out


def main():
    p = print
    p(f"; generated by gen_cputest.py seed={SEED} iterations={ITERS} units={UNITS}")
    p("bits 16\ncpu 486\norg 0x100\n")
    p(f"%define SEED {VARS:#x}\n%define ITER {VARS + 4:#x}\n%define BUF {BUF:#x}\n")
    p("start:")
    p("    cld")
    # optional decimal iteration count on the command line
    p(f"    mov word [ITER], {ITERS}")
    p("    mov si, 0x81\n    xor bx, bx\n    xor cx, cx\n.skip:\n    lodsb\n    cmp al, ' '\n    je .skip")
    p(".dig:\n    cmp al, '0'\n    jb .argdone\n    cmp al, '9'\n    ja .argdone\n    sub al, '0'\n"
      "    movzx ax, al\n    imul bx, bx, 10\n    add bx, ax\n    inc cx\n    lodsb\n    jmp .dig")
    p(".argdone:\n    jcxz .noarg\n    test bx, bx\n    jz .noarg\n    mov [ITER], bx\n.noarg:")
    p("    mov ax, [ITER]\n    mov [VARS_N], ax")
    p("    call rtc_secs\n    mov [VARS_R0], eax")
    p("    xor eax, eax\n    mov es, ax\n    mov eax, [es:0x46c]\n    mov [VARS_T0], eax")
    p("    push ds\n    pop es")
    p(f"    mov dword [SEED], {0x9E3779B9 ^ SEED:#x}")
    p("    xor esi, esi\n    xor edi, edi")
    p("outer:")
    # fill the buffer and the four working registers from the PRNG
    p(f"    mov bp, BUF\n    mov cx, {BUFDWORDS}\n.fill:\n    call rnd\n    mov [bp], eax\n    add bp, 4\n    loop .fill")
    p("    call rnd\n    mov ebx, eax\n    call rnd\n    mov ecx, eax\n    call rnd\n    mov edx, eax\n    call rnd")
    for _ in range(UNITS):
        for line in unit():
            p(("    " + line) if not line.endswith(":") else line)
    # fold the buffer into the hash
    p(f"    mov bp, BUF\n    mov cx, {BUFDWORDS}\n.hb:\n    add esi, [bp]\n    rol esi, 5\n    add bp, 4\n    loop .hb")
    p("    dec word [ITER]\n    jnz outer")
    # print results
    p("    mov dx, msg_hash\n    mov ah, 9\n    int 0x21")
    p("    mov eax, esi\n    call phex\n    mov dl, ' '\n    mov ah, 2\n    int 0x21\n    mov eax, edi\n    call phex")
    p("    mov dx, msg_ticks\n    mov ah, 9\n    int 0x21")
    p("    xor eax, eax\n    mov es, ax\n    mov eax, [es:0x46c]\n    sub eax, [VARS_T0]\n    call pdec")
    p("    mov dx, msg_secs\n    mov ah, 9\n    int 0x21")
    p("    call rtc_secs\n    sub eax, [VARS_R0]\n    jns .pos\n    add eax, 86400\n.pos:\n    call pdec")
    p("    mov dx, msg_iters\n    mov ah, 9\n    int 0x21")
    p("    movzx eax, word [VARS_N]\n    call pdec")
    p("    mov dx, msg_end\n    mov ah, 9\n    int 0x21")
    p("    mov ax, 0x4c00\n    int 0x21\n")
    # xorshift32 PRNG -> eax (preserves other registers)
    p("rnd:\n    mov eax, [SEED]\n    push edx\n    mov edx, eax\n    shl edx, 13\n    xor eax, edx\n"
      "    mov edx, eax\n    shr edx, 17\n    xor eax, edx\n    mov edx, eax\n    shl edx, 5\n    xor eax, edx\n"
      "    pop edx\n    mov [SEED], eax\n    ret\n")
    # print eax as 8 hex digits
    p("phex:\n    mov cx, 8\n.l:\n    rol eax, 4\n    push eax\n    and al, 0x0f\n    add al, '0'\n"
      "    cmp al, '9'\n    jbe .d\n    add al, 7\n.d:\n    mov dl, al\n    mov ah, 2\n    int 0x21\n"
      "    pop eax\n    loop .l\n    ret\n")
    # print eax as decimal
    p("pdec:\n    mov ebx, 10\n    xor cx, cx\n.l:\n    xor edx, edx\n    div ebx\n    push dx\n    inc cx\n"
      "    test eax, eax\n    jnz .l\n.o:\n    pop dx\n    add dl, '0'\n    mov ah, 2\n    int 0x21\n    loop .o\n    ret\n")
    # real time from the CMOS clock: eax = seconds since midnight
    p("rtc_secs:\n    push ebx\n    push ecx\n    mov al, 4\n    call cmos_bin\n    imul ebx, eax, 3600\n"
      "    mov al, 2\n    call cmos_bin\n    imul eax, eax, 60\n    add ebx, eax\n    mov al, 0\n    call cmos_bin\n"
      "    add eax, ebx\n    pop ecx\n    pop ebx\n    ret\n")
    p("cmos_bin:\n    out 0x70, al\n    in al, 0x71\n    movzx eax, al\n    mov ecx, eax\n    shr ecx, 4\n"
      "    and eax, 0x0f\n    imul ecx, ecx, 10\n    add eax, ecx\n    ret\n")
    p("msg_hash: db 'CPUTEST hash $'")
    p("msg_secs: db '  seconds $'")
    p("msg_iters: db '  iterations $'")
    p("msg_ticks: db 13,10,'ticks $'")
    p("msg_end: db 13,10,'$'")
    p(f"VARS_T0 equ {VARS + 8:#x}")
    p(f"VARS_R0 equ {VARS + 12:#x}")
    p(f"VARS_N equ {VARS + 16:#x}")


main()
