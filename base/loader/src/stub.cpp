#include "ol_loader/stub.hpp"

#include <bit>
#include <initializer_list>
#include <utility>

namespace ol::loader {

namespace {

/* Puts instructions one after the other. */
class CodeWriter {
  public:
    /* A jump whose distance is filled in later. */
    struct Jump {
        size_t end;
    };

    CodeWriter &bytes(std::initializer_list<uint8_t> bytes) {
        code_.insert(code_.end(), bytes);
        return *this;
    }

    CodeWriter &bytes(std::span<const uint8_t> bytes) {
        code_.insert(code_.end(), bytes.begin(), bytes.end());
        return *this;
    }

    /* The bytes of an instruction, followed by a number in it. */
    CodeWriter &with32(std::initializer_list<uint8_t> instruction, uint32_t number) {
        return bytes(instruction).number(number);
    }

    CodeWriter &with64(std::initializer_list<uint8_t> instruction, uint64_t number) {
        return bytes(instruction).number(number);
    }

    CodeWriter &loadRax(uint64_t number) { return with64({0x48, 0xb8}, number); }
    CodeWriter &call(uint64_t address) { return loadRax(address).bytes({0xff, 0xd0}); }

    Jump jumpIfNotZero() {
        bytes({0x75, 0x00});
        return {.end = code_.size()};
    }

    Jump jumpIfNegative() {
        bytes({0x78, 0x00});
        return {.end = code_.size()};
    }

    /* The jump goes to what is written next. */
    void land(Jump jump) { code_[jump.end - 1] = static_cast<uint8_t>(code_.size() - jump.end); }

    MachineCode take() { return std::move(code_); }

  private:
    template <typename T> CodeWriter &number(T number) {
        for (size_t i = 0; i < sizeof number; i++) {
            code_.push_back(static_cast<uint8_t>(number >> (8 * i)));
        }
        return *this;
    }

    MachineCode code_;
};

} // namespace

MachineCode frameTrampoline(uint64_t lockAcquire, uint64_t tick) {
    CodeWriter code;
    code.bytes({0x48, 0x83, 0xec, 0x08}); /* sub rsp, 8 (aligns the stack for the calls) */
    code.call(lockAcquire);               /* rdi still has the lock */
    code.call(tick);
    code.bytes({0x48, 0x83, 0xc4, 0x08}); /* add rsp, 8 */
    code.bytes({0xc3});                   /* ret */
    return code.take();
}

MachineCode padTrampoline(uint64_t previous, uint64_t corePad) {
    CodeWriter code;
    code.bytes({0x53});             /* push rbx */
    code.bytes({0x41, 0x54});       /* push r12 */
    code.bytes({0x41, 0x55});       /* push r13 */
    code.bytes({0x41, 0x89, 0xfc}); /* mov r12d, edi (which controller) */
    code.bytes({0x48, 0x89, 0xf3}); /* mov rbx, rsi (its state) */
    code.call(previous);
    code.bytes({0x41, 0x89, 0xc5}); /* mov r13d, eax (the result) */
    code.bytes({0x85, 0xc0});       /* test eax, eax */
    const CodeWriter::Jump failed = code.jumpIfNotZero();

    code.bytes({0x8b, 0x3b});                   /* mov edi, [rbx] (the buttons) */
    code.bytes({0x0f, 0xb6, 0x73, 0x04});       /* movzx esi, byte [rbx+4] (the sticks) */
    code.bytes({0x83, 0xee, 0x80});             /* sub esi, 0x80 */
    code.bytes({0x0f, 0xb6, 0x53, 0x05});       /* movzx edx, byte [rbx+5] */
    code.bytes({0x83, 0xea, 0x80});             /* sub edx, 0x80 */
    code.bytes({0x0f, 0xb6, 0x4b, 0x06});       /* movzx ecx, byte [rbx+6] */
    code.bytes({0x83, 0xe9, 0x80});             /* sub ecx, 0x80 */
    code.bytes({0x44, 0x0f, 0xb6, 0x43, 0x07}); /* movzx r8d, byte [rbx+7] */
    code.bytes({0x41, 0x83, 0xe8, 0x80});       /* sub r8d, 0x80 */
    code.bytes({0x45, 0x89, 0xe1});             /* mov r9d, r12d */
    code.call(corePad);
    code.bytes({0x89, 0xc1});             /* mov ecx, eax */
    code.bytes({0xf7, 0xd1});             /* not ecx */
    code.bytes({0x21, 0x0b});             /* and [rbx], ecx (hides these buttons from the game) */
    code.bytes({0x48, 0xc1, 0xe8, 0x20}); /* shr rax, 32 */
    code.bytes({0x89, 0x43, 0x04});       /* mov [rbx+4], eax (both sticks) */

    code.land(failed);
    code.bytes({0x44, 0x89, 0xe8}); /* mov eax, r13d */
    code.bytes({0x41, 0x5d});       /* pop r13 */
    code.bytes({0x41, 0x5c});       /* pop r12 */
    code.bytes({0x5b});             /* pop rbx */
    code.bytes({0xc3});             /* ret */
    return code.take();
}

MachineCode renderTrampoline(uint64_t previous, uint64_t coreRender) {
    CodeWriter code;
    code.bytes({0x53});                   /* push rbx */
    code.bytes({0x41, 0x54});             /* push r12 */
    code.bytes({0x48, 0x83, 0xec, 0x08}); /* sub rsp, 8 (aligns the stack for the calls) */
    code.bytes({0x48, 0x89, 0xfb});       /* mov rbx, rdi (the holder) */
    code.call(previous);
    code.bytes({0x49, 0x89, 0xc4}); /* mov r12, rax (the result) */
    code.bytes({0x48, 0x89, 0xdf}); /* mov rdi, rbx */
    code.call(coreRender);
    code.bytes({0x4c, 0x89, 0xe0});       /* mov rax, r12 */
    code.bytes({0x48, 0x83, 0xc4, 0x08}); /* add rsp, 8 */
    code.bytes({0x41, 0x5c});             /* pop r12 */
    code.bytes({0x5b});                   /* pop rbx */
    code.bytes({0xc3});                   /* ret */
    return code.take();
}

MachineCode imageTrampoline(uint64_t previous, uint64_t coreImage) {
    CodeWriter code;
    code.bytes({0x48, 0x83, 0xec, 0x38});       /* sub rsp, 0x38 (for the arguments; keeps the stack aligned) */
    code.bytes({0x48, 0x89, 0x3c, 0x24});       /* mov [rsp], rdi */
    code.bytes({0x48, 0x89, 0x74, 0x24, 0x08}); /* mov [rsp+0x08], rsi */
    code.bytes({0x48, 0x89, 0x54, 0x24, 0x10}); /* mov [rsp+0x10], rdx */
    code.bytes({0x48, 0x89, 0x4c, 0x24, 0x18}); /* mov [rsp+0x18], rcx */
    code.bytes({0x4c, 0x89, 0x44, 0x24, 0x20}); /* mov [rsp+0x20], r8 */
    code.bytes({0x4c, 0x89, 0x4c, 0x24, 0x28}); /* mov [rsp+0x28], r9 */
    code.call(coreImage);
    code.bytes({0x48, 0x85, 0xc0}); /* test rax, rax */
    const CodeWriter::Jump served = code.jumpIfNotZero();

    code.bytes({0x48, 0x8b, 0x3c, 0x24});       /* mov rdi, [rsp] */
    code.bytes({0x48, 0x8b, 0x74, 0x24, 0x08}); /* mov rsi, [rsp+0x08] */
    code.bytes({0x48, 0x8b, 0x54, 0x24, 0x10}); /* mov rdx, [rsp+0x10] */
    code.bytes({0x48, 0x8b, 0x4c, 0x24, 0x18}); /* mov rcx, [rsp+0x18] */
    code.bytes({0x4c, 0x8b, 0x44, 0x24, 0x20}); /* mov r8, [rsp+0x20] */
    code.bytes({0x4c, 0x8b, 0x4c, 0x24, 0x28}); /* mov r9, [rsp+0x28] */
    code.call(previous);

    code.land(served);
    code.bytes({0x48, 0x83, 0xc4, 0x38}); /* add rsp, 0x38 */
    code.bytes({0xc3});                   /* ret */
    return code.take();
}

MachineCode soundTrampoline(uint64_t previous, uint64_t coreSound) {
    CodeWriter code;
    code.bytes({0x53});                   /* push rbx */
    code.bytes({0x41, 0x54});             /* push r12 */
    code.bytes({0x48, 0x83, 0xec, 0x08}); /* sub rsp, 8 (aligns the stack for the calls) */
    code.bytes({0x48, 0x89, 0xfb});       /* mov rbx, rdi (the sound) */
    code.call(previous);
    code.bytes({0x49, 0x89, 0xc4}); /* mov r12, rax (the result) */
    code.bytes({0x48, 0x89, 0xdf}); /* mov rdi, rbx */
    code.bytes({0x0f, 0xb6, 0xf0}); /* movzx esi, al */
    code.call(coreSound);
    code.bytes({0x4c, 0x89, 0xe0});       /* mov rax, r12 */
    code.bytes({0x48, 0x83, 0xc4, 0x08}); /* add rsp, 8 */
    code.bytes({0x41, 0x5c});             /* pop r12 */
    code.bytes({0x5b});                   /* pop rbx */
    code.bytes({0xc3});                   /* ret */
    return code.take();
}

MachineCode codeTrampoline(uint64_t routine, std::span<const uint8_t> replaced, uint64_t next) {
    const auto restoreRegisters = [](CodeWriter &code) {
        code.bytes({0x41, 0x5f, 0x41, 0x5e, 0x41, 0x5d, 0x41, 0x5c}); /* pop r15, r14, r13, r12 */
        code.bytes({0x41, 0x5b, 0x41, 0x5a, 0x41, 0x59, 0x41, 0x58}); /* pop r11, r10, r9, r8 */
        code.bytes({0x5f, 0x5e, 0x5d, 0x5b, 0x5a, 0x59, 0x58, 0x9d}); /* pop rdi, rsi, rbp, rbx, rdx, rcx, rax, flags */
        code.bytes({0x48, 0x8d, 0xa4, 0x24, 0x80, 0x00, 0x00, 0x00}); /* lea rsp, [rsp+0x80] */
    };
    CodeWriter code;
    code.bytes({0x48, 0x8d, 0x64, 0x24, 0x80}); /* lea rsp, [rsp-0x80] (a function may use so much below its stack) */
    code.bytes({0x9c, 0x50, 0x51, 0x52, 0x53, 0x55, 0x56, 0x57}); /* push flags, rax, rcx, rdx, rbx, rbp, rsi, rdi */
    code.bytes({0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53}); /* push r8, r9, r10, r11 */
    code.bytes({0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57}); /* push r12, r13, r14, r15 */
    code.bytes({0x48, 0x89, 0xe3});                               /* mov rbx, rsp */
    code.bytes({0x48, 0x89, 0xe7});                               /* mov rdi, rsp (the Registers) */
    code.bytes({0x48, 0x83, 0xe4, 0xf0});                         /* and rsp, -16 */
    code.with32({0x48, 0x81, 0xec}, 0x200);                       /* sub rsp, 0x200 */
    code.bytes({0x48, 0x0f, 0xae, 0x04, 0x24});                   /* fxsave64 [rsp] */
    code.bytes({0xfc});                                           /* cld */
    code.call(routine);
    code.bytes({0x48, 0x0f, 0xae, 0x0c, 0x24}); /* fxrstor64 [rsp] */
    code.bytes({0x48, 0x89, 0xdc});             /* mov rsp, rbx */
    code.bytes({0x84, 0xc0});                   /* test al, al */
    const CodeWriter::Jump goesOn = code.jumpIfNotZero();
    restoreRegisters(code);
    code.bytes({0xc3}); /* ret */

    code.land(goesOn);
    restoreRegisters(code);
    code.bytes(replaced);
    code.with64({0xff, 0x25, 0x00, 0x00, 0x00, 0x00}, next); /* jmp to the address that follows */
    return code.take();
}

MachineCode sharedMemoryStub(const SharedMemoryCalls &calls, const SharedMemoryName &name, uint64_t place,
                             uint32_t size, uint64_t next) {
    constexpr uint32_t openReadWrite = 2;
    constexpr uint32_t mapReadWrite = 3;
    constexpr uint32_t sharedAtFreePlace = 0x91; /* MAP_SHARED | MAP_FIXED | MAP_NO_OVERWRITE */
    constexpr uint32_t errorsStart = 0xfffff000; /* mmap returns -1 to -4095 when it fails */
    CodeWriter code;
    code.bytes({0x53});             /* push rbx */
    code.bytes({0x57, 0x56, 0x52}); /* push rdi, rsi, rdx (the arguments) */
    code.loadRax(std::bit_cast<uint64_t>(name));
    code.bytes({0x50});             /* push rax (this also aligns the stack for the calls) */
    code.bytes({0x48, 0x89, 0xe7}); /* mov rdi, rsp */
    code.with32({0xbe}, openReadWrite);
    code.bytes({0x31, 0xd2}); /* xor edx, edx */
    code.call(calls.open);
    code.bytes({0x85, 0xc0}); /* test eax, eax */
    const CodeWriter::Jump failed = code.jumpIfNegative();

    code.bytes({0x89, 0xc3});         /* mov ebx, eax (the file) */
    code.with64({0x48, 0xbf}, place); /* mov rdi, place */
    code.with32({0xbe}, size);
    code.with32({0xba}, mapReadWrite);
    code.with32({0xb9}, sharedAtFreePlace);
    code.bytes({0x41, 0x89, 0xd8}); /* mov r8d, ebx */
    code.bytes({0x45, 0x31, 0xc9}); /* xor r9d, r9d */
    code.call(calls.map);
    code.with32({0x48, 0x3d}, errorsStart); /* cmp rax, -4096 */
    code.bytes({0x73, 0x03});               /* jae over the next instruction */
    code.bytes({0x48, 0x89, 0x00});         /* mov [rax], rax */
    code.bytes({0x89, 0xdf});               /* mov edi, ebx */
    code.call(calls.close);

    code.land(failed);
    code.bytes({0x48, 0x83, 0xc4, 0x08}); /* add rsp, 8 */
    code.bytes({0x5a, 0x5e, 0x5f});       /* pop rdx, rsi, rdi */
    code.bytes({0x5b});                   /* pop rbx */
    code.loadRax(next);
    code.bytes({0xff, 0xe0}); /* jmp rax */
    return code.take();
}

} // namespace ol::loader
