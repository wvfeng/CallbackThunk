#include <callback_thunk/detail/native_thunk.hpp>

#if !defined(_M_X64) || defined(_M_ARM64EC)
#error CallbackThunk requires the Windows x64 ABI
#endif

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <initializer_list>
#include <memory>
#include <new>
#include <stdexcept>
#include <system_error>

namespace callback_thunk::detail {
namespace {

// One allocation contains the entry point and any metadata used by the unwinder.
// The copy loop has a fixed code size regardless of the number of stack arguments.
struct Page {
    BYTE code[96];
    RUNTIME_FUNCTION function;
    BYTE unwind[8];
};

class Emitter {
public:
    explicit Emitter(Page& page) : page_(page) {}

    void generate(std::size_t arity, const void* context, std::uintptr_t target)
    {
        if (arity < 4) {
            // The next unused integer register is RCX, RDX, R8 or R9.
            constexpr BYTE registers[4][2] = {
                {0x48, 0xB9}, {0x48, 0xBA}, {0x49, 0xB8}, {0x49, 0xB9}
            };
            emit({registers[arity][0], registers[arity][1]});
            immediate(context);
            emit({0x48, 0xB8}); // mov rax, target
            immediate(target);
            emit({0xFF, 0xE0}); // jmp rax (leaf, no stack frame)
            return;
        }

        // Four home slots, the original stack arguments and the context.
        // RSP is 8 mod 16 on entry and must be 0 mod 16 at the call.
        const auto count = static_cast<DWORD>(arity);
        const DWORD frame = ((count + 1) / 2) * 16 + 8;
        emit({0x48, 0x81, 0xEC}); // sub rsp, frame
        immediate(frame);
        const auto prolog = static_cast<BYTE>(size_);

        if (count > 4) {
            copy_stack_arguments(count - 4, frame);
        }

        emit({0x48, 0xB8}); // mov rax, context
        immediate(context);
        emit({0x48, 0x89, 0x84, 0x24}); // mov [rsp + count*8], rax
        immediate(count * 8);
        emit({0x48, 0xB8}); // mov rax, target
        immediate(target);
        emit({0xFF, 0xD0});       // call rax
        emit({0x48, 0x81, 0xC4}); // add rsp, frame
        immediate(frame);
        emit({0xC3}); // ret
        write_unwind_info(prolog, frame);
    }

private:
    void copy_stack_arguments(DWORD slots, DWORD frame)
    {
        // Copy slots backwards using only volatile registers. At r10 == 1
        // the first stack argument moves from old RSP + 40 to new RSP + 32.
        emit({0x41, 0xBA}); // mov r10d, slots
        immediate(slots);
        const DWORD loop = size_;
        emit({0x4A, 0x8B, 0x84, 0xD4}); // mov rax, [rsp + 8*r10 + frame + 32]
        immediate(frame + 32);
        emit({0x4A, 0x89, 0x44, 0xD4, 0x18}); // mov [rsp + 8*r10 + 24], rax
        emit({0x41, 0xFF, 0xCA});             // dec r10d
        emit({0x75, static_cast<BYTE>(loop - (size_ + 2))}); // jnz loop
    }

    void write_unwind_info(BYTE prolog, DWORD frame)
    {
        // Version 1 UNWIND_INFO. Only the stack allocation needs unwinding.
        page_.function.EndAddress = size_;
        page_.function.UnwindData = offsetof(Page, unwind);
        auto& info = page_.unwind;
        info[0] = 1;
        info[1] = prolog;
        info[4] = prolog;
        if (frame <= 128) {
            info[2] = 1;
            info[5] = static_cast<BYTE>(((frame / 8 - 1) << 4) | 2); // UWOP_ALLOC_SMALL
        } else {
            info[2] = 2;
            info[5] = 1; // UWOP_ALLOC_LARGE
            const auto slots = static_cast<WORD>(frame / 8);
            std::memcpy(info + 6, &slots, sizeof(slots));
        }
    }

    void emit(std::initializer_list<BYTE> bytes) { append(bytes.begin(), bytes.size()); }

    template<class T>
    void immediate(T value)
    {
        static_assert(sizeof(T) == 4 || sizeof(T) == 8);
        append(&value, sizeof(value));
    }

    void append(const void* data, std::size_t length)
    {
        if (length > sizeof(page_.code) - size_) {
            throw std::length_error("CallbackThunk code buffer exceeded");
        }
        std::memcpy(page_.code + size_, data, length);
        size_ += static_cast<DWORD>(length);
    }

    Page& page_;
    DWORD size_ = 0;
};

void release(void* page) noexcept
{
    VirtualFree(page, 0, MEM_RELEASE);
}

[[noreturn]] void throw_last_error(const char* operation)
{
    const auto error = static_cast<int>(GetLastError());
    throw std::system_error(error, std::system_category(), operation);
}

} // namespace

Thunk::Thunk(std::size_t arity, const void* context, std::uintptr_t target)
{
    // Larger frames would require probing the Windows guard page.
    if (arity > 510) {
        throw std::length_error("CallbackThunk supports up to 510 arguments");
    }

    auto* memory = VirtualAlloc(nullptr, sizeof(Page), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!memory) {
        throw_last_error("VirtualAlloc");
    }
    std::unique_ptr<Page, decltype(&release)> page(new (memory) Page{}, release);
    Emitter(*page).generate(arity, context, target);

    DWORD previous;
    if (!VirtualProtect(memory, sizeof(Page), PAGE_EXECUTE_READ, &previous)) {
        throw_last_error("VirtualProtect");
    }
    if (!FlushInstructionCache(GetCurrentProcess(), memory, sizeof(Page))) {
        throw_last_error("FlushInstructionCache");
    }
    if (page->function.EndAddress &&
        !RtlAddFunctionTable(&page->function, 1, reinterpret_cast<DWORD64>(memory))) {
        throw std::runtime_error("RtlAddFunctionTable failed");
    }
    entry_ = page.release();
}

Thunk::~Thunk()
{
    auto* page = static_cast<Page*>(entry_);
    if (page->function.EndAddress) {
        RtlDeleteFunctionTable(&page->function);
    }
    release(page);
}

} // namespace callback_thunk::detail
