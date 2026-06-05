# C++ Code Style Guide

> **Scope**: General-purpose C++ projects (desktop apps, Qt, tooling, libraries, etc.).
> This guide does **not** assume any specific framework. Framework-specific conventions
> (e.g. Qt signal/slot naming) take precedence within their own domain but should otherwise
> follow this guide.

---

## Table of Contents

1. [Naming Conventions](#1-naming-conventions)
2. [Formatting](#2-formatting)
3. [Language Features & Modifiers](#3-language-features--modifiers)
4. [Files & Headers](#4-files--headers)
5. [Variable Declarations & Alignment](#5-variable-declarations--alignment)
6. [Functions & Parameters](#6-functions--parameters)
7. [Memory Management](#7-memory-management)
8. [Error Handling](#8-error-handling)
9. [Lambda Expressions](#9-lambda-expressions)
10. [Templates](#10-templates)
11. [Concurrency & Thread Safety](#11-concurrency--thread-safety)
12. [Commenting Guidelines](#12-commenting-guidelines)
13. [Class Layout & Grouping](#13-class-layout--grouping)

---

## 1. Naming Conventions

### 1.1 Types & Functions

Classes, structs, enums, and functions all use **PascalCase** with **no prefix**.

```cpp
// Good
class AudioManager { ... };
struct WindowConfig { ... };
enum class RenderMode { ... };

void CalculateLayout();
```

### 1.2 Variables

Variable names use **PascalCase**. Hungarian notation is not used (except for booleans).
Do not use underscores as a prefix or suffix.

```cpp
// Good
int32_t HealthPoints;
float MovementSpeed;

// Avoid
int32_t healthPoints;    // camelCase
float _movementSpeed;    // leading underscore
float movementSpeed_;    // trailing underscore
```

### 1.3 Booleans

All boolean variables and functions that return `bool` **must** be prefixed with a lowercase `b`.
This makes them instantly recognizable at the call site.

```cpp
bool bIsVisible;
bool bHasConnection;

bool bIsWindowReady() const;
```

### 1.4 Function Parameters

To disambiguate parameters from member variables and local variables at a glance:

- **Input parameters**: prefix with `In` — `InWidth`, `InConfig`
- **Output parameters** (non-`const` reference or pointer used as output): prefix with `Out` — `OutResult`, `OutErrorCode`
- **Input-output parameters** (read and written): prefix with `InOut` — `InOutBuffer`

```cpp
// Good
void Resize(int32_t InWidth, int32_t InHeight);
bool TryParse(const std::string& InText, int32_t& OutValue);
void AppendData(std::vector<uint8_t>& InOutBuffer, const uint8_t* InData, size_t InSize);

// Avoid — ambiguous at the call site
void Resize(int32_t Width, int32_t Height);
```

> **Local variables** inside a function body use plain PascalCase with no prefix.
> They are scoped and their origin is unambiguous.

```cpp
void AudioManager::Play(const std::string& InClipName)
{
    AudioClip* Clip = FindClip(InClipName);   // local variable — no prefix
    float Volume    = CalculateVolume(Clip);
    ...
}
```

### 1.5 Constants & Macros

- **`constexpr` / `const` constants**: PascalCase. Prefer these over macros for values.
- **Macros**: ALL_CAPS with underscores. Use only when no language-level alternative exists.

```cpp
constexpr float DefaultTimeout  = 30.0f;
constexpr int32_t MaxRetryCount = 3;

#define ASSERT_VALID(Ptr) ...   // only when constexpr / inline won't work
```

### 1.6 Namespaces

Namespaces use **PascalCase** and are kept short and meaningful.
Avoid `using namespace` in header files. In `.cpp` files it is acceptable only within a limited scope.

```cpp
namespace Audio
{
    namespace Internal
    {
        void MixChannels();
    }
}

// .cpp — acceptable
using namespace Audio;

// .h — never
using namespace std; // forbidden in headers
```

---

## 2. Formatting

### 2.1 Brace Style

Use **Allman style**. Every `{` and `}` lives on its own line.
Even single-statement `if` bodies must have braces.

```cpp
// Good
if (bIsConnected)
{
    SendPacket();
}
else
{
    Reconnect();
}

// Avoid
if (bIsConnected) {
    SendPacket();
}

if (bIsConnected) SendPacket();   // strictly forbidden
```

### 2.2 Indentation & Spacing

- Use **4 spaces** per indent level (no tabs, or configure your editor to emit spaces).
- Binary operators have a space on each side.
- A space follows each comma in argument lists.
- No trailing whitespace on any line.

```cpp
// Good
TotalSize = BaseSize + ExtraSize;
InitWindow(InWidth, InHeight, InTitle);
```

### 2.3 Pointers & References

`*` and `&` attach to the **type**, not the variable name.

```cpp
// Good
AudioClip*        Clip;
const WindowConfig& Config;

// Avoid
AudioClip        *Clip;
const WindowConfig &Config;
```

When declaring multiple pointers on one line, declare them separately to keep the rule unambiguous.

```cpp
// Good
int32_t* First;
int32_t* Second;

// Avoid
int32_t *First, *Second;
```

### 2.4 Line Length

Keep lines at or under **120 characters**. Prefer 100 where practical.
Break long function signatures at the parameter list, aligning parameters under the first:

```cpp
bool TryConnect(
    const std::string& InHost,
    uint16_t           InPort,
    int32_t            InTimeoutMs,
    std::string&       OutErrorMessage);
```

---

## 3. Language Features & Modifiers

### 3.1 Const Correctness

`const` usage is non-negotiable. If something does not need to mutate, it must be `const`.

- Pass large objects as `const Type&` by default.
- Mark every member function that does not mutate state as `const`.
- Prefer `const` local variables unless reassignment is explicitly needed.

```cpp
void Render(const Scene& InScene) const;
int32_t GetWidth() const;
void PrintNames(const std::vector<std::string>& InNames);
```

### 3.2 Override & Virtual

Use `override` on every overriding function. Do **not** repeat `virtual` on the derived class.

```cpp
class Widget
{
public:
    virtual void Paint(Painter& InPainter) = 0;
};

class Button : public Widget
{
public:
    void Paint(Painter& InPainter) override;   // Good
};
```

### 3.3 Type Casting

C-style casts are forbidden. Use C++ named casts exclusively.

| Cast | When to use |
|------|-------------|
| `static_cast` | Well-defined conversions (numeric, upcast) |
| `dynamic_cast` | Polymorphic downcast; check result for `nullptr` |
| `reinterpret_cast` | Low-level bit reinterpretation; rare, document why |
| `const_cast` | Removing `const`; only when interfacing with legacy APIs |

```cpp
// Good
float Ratio = static_cast<float>(PixelCount) / static_cast<float>(TotalPixels);

// Avoid
float Ratio = (float)PixelCount / (float)TotalPixels;
```

### 3.4 `auto`

Use `auto` only when it genuinely improves readability — not as a shortcut to avoid writing types.

**Permitted:**

```cpp
// Type is obvious from the right-hand side
auto Window  = std::make_unique<MainWindow>();
auto Config  = CreateDefaultConfig();

// Iterators and complex template types
auto It = LookupTable.find(InKey);
for (const auto& [Key, Value] : SettingsMap) { ... }

// Range-based for loops
for (const auto& Clip : AudioClips) { ... }
```

**Avoid:**

```cpp
// Type is not obvious — forces the reader to look elsewhere
auto Result = Process(InData);
auto Count  = GetCount();
```

### 3.5 Enums

Always use `enum class` with an explicit underlying type.

```cpp
enum class ConnectionState : uint8_t
{
    Disconnected,
    Connecting,
    Connected,
    Failed
};
```

### 3.6 `[[nodiscard]]`

Mark functions whose return values must not be silently discarded.

```cpp
[[nodiscard]] bool Initialize();
[[nodiscard]] std::unique_ptr<Socket> CreateSocket(const std::string& InAddress);
```

### 3.7 Structured Bindings & Modern Syntax

C++17 and later features are encouraged where they aid clarity.

```cpp
// Structured binding
if (auto [It, bInserted] = Cache.emplace(InKey, InValue); bInserted)
{
    OnCacheUpdated();
}

// std::optional for nullable returns
std::optional<Config> LoadConfig(const std::string& InPath);
if (auto Cfg = LoadConfig(InPath))
{
    Apply(*Cfg);
}
```

---

## 4. Files & Headers

### 4.1 `#pragma once`

Every header file begins with `#pragma once`.

### 4.2 Include Order

Organize `#include` directives in the following groups, **separated by a blank line**,
and sorted **alphabetically within each group**:

1. Corresponding header (in `.cpp` files, include its own `.h` first)
2. Standard library headers (`<algorithm>`, `<string>`, …)
3. Third-party library headers (`<QWidget>`, `<nlohmann/json.hpp>`, …)
4. Project headers (`"Core/AudioManager.h"`, …)

```cpp
// AudioManager.cpp

#include "AudioManager.h"          // 1. own header first

#include <algorithm>               // 2. standard library
#include <cstdint>
#include <vector>

#include <portaudio.h>             // 3. third-party

#include "Core/Logger.h"           // 4. project headers
#include "Platform/FileSystem.h"
```

> Keeping the corresponding header first ensures it is self-contained
> and does not silently depend on includes from its `.cpp`.

### 4.3 Forward Declarations

In header files, prefer forward declarations over `#include` when you only need a pointer or reference.

```cpp
#pragma once

// Forward declaration — no #include needed
class Renderer;
class AudioClip;

class Scene
{
public:
    void Draw(Renderer& InRenderer) const;
    void AddClip(AudioClip* InClip);

private:
    std::vector<AudioClip*> Clips;
};
```

### 4.4 Header Self-Containment

Every header must compile cleanly on its own — it must include everything it directly uses.
If a header needs `std::string`, it must `#include <string>`, even if other headers happen to pull it in.

### 4.5 Inline Functions & Templates in Headers

Keep header files free of implementation where possible.
Exception: function templates and `inline` functions that must be visible to all translation units belong in the header (or a `.inl` file included at the bottom of the header).

```cpp
// MyClass.h
template <typename T>
T Clamp(T InValue, T InMin, T InMax);

#include "MyClass.inl"   // template implementations
```

---

## 5. Variable Declarations & Alignment

### 5.1 Aligning Equals Signs

In blocks of consecutive declarations or assignments, align `=` signs for readability.

```cpp
// Good
int32_t WindowWidth    = 1920;
int32_t WindowHeight   = 1080;
float   AspectRatio    = 16.0f / 9.0f;
bool    bIsFullscreen  = false;

// Avoid
int32_t WindowWidth = 1920;
int32_t WindowHeight = 1080;
float AspectRatio = 16.0f / 9.0f;
bool bIsFullscreen = false;
```

### 5.2 One Variable Per Declaration

Declare one variable per line. Never combine multiple declarations.

```cpp
// Good
int32_t Width;
int32_t Height;

// Avoid
int32_t Width, Height;
```

### 5.3 Initialize at Declaration

Always initialize variables at the point of declaration.
Uninitialized variables are a source of undefined behavior.

```cpp
// Good
int32_t RetryCount  = 0;
float   Opacity     = 1.0f;
bool    bIsReady    = false;

// Avoid
int32_t RetryCount;   // uninitialized
```

---

## 6. Functions & Parameters

### 6.1 Single Responsibility

A function should do one thing. If its name requires "and" to describe it, split it.

```cpp
// Good
void LoadAssets();
void BuildScene();

// Avoid
void LoadAssetsAndBuildScene();
```

### 6.2 Parameter Count

Prefer no more than **4–5 parameters**. When more are needed, group related parameters into a struct.

```cpp
// Avoid
void CreateWindow(int32_t InX, int32_t InY, int32_t InWidth, int32_t InHeight,
                  const std::string& InTitle, bool bInFullscreen, bool bInResizable);

// Good
struct WindowDesc
{
    int32_t     X           = 0;
    int32_t     Y           = 0;
    int32_t     Width       = 1280;
    int32_t     Height      = 720;
    std::string Title       = "App";
    bool        bFullscreen = false;
    bool        bResizable  = true;
};

void CreateWindow(const WindowDesc& InDesc);
```

### 6.3 Keep Names on Unused Parameters

Even when a parameter is unused, write its name. Use `[[maybe_unused]]` or a comment to suppress warnings.

```cpp
// Good
void OnResize(int32_t InWidth, [[maybe_unused]] int32_t InHeight)
{
    UpdateScrollbar(InWidth);
}

// Good
void OnResize(int32_t InWidth, int32_t /*InHeight*/)
{
    UpdateScrollbar(InWidth);
}

// Avoid
void OnResize(int32_t InWidth, int32_t)
{
    UpdateScrollbar(InWidth);
}
```

### 6.4 Return Values Over Output Parameters

Prefer returning values to using `Out` parameters. Reserve `Out` parameters for cases where
multiple values must be returned and `std::tuple` / a result struct would be less clear.

```cpp
// Prefer
std::string GetDisplayName() const;
std::optional<Config> TryLoadConfig(const std::string& InPath);

// Acceptable for multiple outputs with clear semantics
bool TryResolveAddress(const std::string& InHost, std::string& OutIP, uint16_t& OutPort);
```

---

## 7. Memory Management

### 7.1 Ownership Hierarchy

Always make ownership explicit. Choose the right type for the job:

| Type | Semantics | When to use |
|------|-----------|-------------|
| `std::unique_ptr<T>` | Sole ownership | Default for heap-allocated objects |
| `std::shared_ptr<T>` | Shared ownership | Only when ownership is genuinely shared |
| `std::weak_ptr<T>` | Non-owning observer of shared object | Break `shared_ptr` cycles; cache references |
| Raw pointer `T*` | Non-owning reference | Observe/borrow; never own |
| Reference `T&` | Non-owning, guaranteed non-null | Prefer over raw pointer when optional-ness is not needed |

```cpp
// Good — ownership is clear
class AssetManager
{
public:
    std::unique_ptr<Texture> LoadTexture(const std::string& InPath);

private:
    std::vector<std::unique_ptr<AudioClip>> Clips;
};

// Borrowing — caller does not own
void Render(const Texture* InTexture);   // may be null
void Render(const Texture& InTexture);   // guaranteed non-null
```

### 7.2 Prefer `make_unique` / `make_shared`

Never call `new` / `delete` directly. Use factory functions.

```cpp
// Good
auto Window  = std::make_unique<MainWindow>(InConfig);
auto Session = std::make_shared<NetworkSession>(InAddress);

// Avoid
MainWindow* Window = new MainWindow(InConfig);   // who deletes this?
```

### 7.3 Avoid `shared_ptr` by Default

`shared_ptr` is expensive (atomic reference count). Use `unique_ptr` unless shared ownership
is a genuine design requirement, not just convenient.

### 7.4 RAII

Resource acquisition must happen in constructors; release in destructors.
Never manage resources manually in separate `Init()` / `Cleanup()` pairs when RAII is viable.

```cpp
// Good — FileHandle closes itself
class FileHandle
{
public:
    explicit FileHandle(const std::string& InPath);
    ~FileHandle();   // closes the file

private:
    FILE* Handle = nullptr;
};
```

---

## 8. Error Handling

### 8.1 Choose a Strategy and Be Consistent

Pick **one primary error handling strategy per layer** of your application and document it.
Mixing exceptions and error codes in the same API is confusing.

| Strategy | When to use |
|----------|-------------|
| Exceptions | General application logic where exceptional failures can propagate up a call stack |
| `std::optional<T>` | Functions that may produce no result (not an error, just empty) |
| `std::expected<T, E>` (C++23) | Functions that return a result or a typed error; preferred over error codes |
| Error code / enum | Low-level or performance-critical code; C interop |
| `assert` / `[[assume]]` | Programmer errors (precondition violations); never for runtime errors |

### 8.2 Exceptions

If the project uses exceptions:

- Only throw on **truly exceptional** conditions, not for normal control flow.
- Throw by value, catch by `const` reference.
- Mark functions that cannot throw as `noexcept`.

```cpp
// Good
void Connect(const std::string& InAddress);   // may throw NetworkException

Socket& GetSocket() noexcept;                 // guaranteed not to throw

try
{
    Connect(InAddress);
}
catch (const NetworkException& Ex)
{
    Logger::Error("Connection failed: {}", Ex.what());
}
```

### 8.3 `std::optional` for Nullable Results

```cpp
std::optional<Config> TryLoadConfig(const std::string& InPath)
{
    if (!FileExists(InPath))
    {
        return std::nullopt;
    }
    return ParseConfig(InPath);
}

// Usage
if (auto Cfg = TryLoadConfig(InPath))
{
    Apply(*Cfg);
}
```

### 8.4 Assertions for Preconditions

Use `assert()` (or a project-level macro) to catch programmer errors in debug builds.
Never use assertions for conditions that can legitimately occur at runtime.

```cpp
void SetVolume(float InVolume)
{
    assert(InVolume >= 0.0f && InVolume <= 1.0f);   // programmer error if violated
    MasterVolume = InVolume;
}
```

---

## 9. Lambda Expressions

### 9.1 Capture Lists

Never use default capture `[=]` or `[&]` without a strong reason.
Capture explicitly to make ownership and lifetime dependencies visible.

```cpp
// Good — explicit capture
auto OnClick = [this, InButtonId]()
{
    HandleButtonClick(InButtonId);
};

// Avoid — [&] can dangle if the lambda outlives local variables
auto Task = [&]() { ProcessData(LocalBuffer); };

// Avoid — [=] silently copies everything, including this
auto Task = [=]() { ... };
```

### 9.2 Lifetime Caution

When a lambda captures `this` and may outlive the object (e.g. async callbacks, stored lambdas):

```cpp
// Use a weak_ptr guard to avoid use-after-free
auto WeakSelf = std::weak_ptr<AudioManager>(shared_from_this());

Scheduler::Post([WeakSelf]()
{
    if (auto Self = WeakSelf.lock())
    {
        Self->OnPlaybackFinished();
    }
});
```

### 9.3 Naming & Length

- Short lambdas (1–3 lines) may be inline.
- Longer logic should be extracted to a named private member function.
- When a lambda is stored in a variable, give the variable a descriptive name.

```cpp
// Good — short, inline
std::sort(Items.begin(), Items.end(), [](const Item& InA, const Item& InB)
{
    return InA.Priority > InB.Priority;
});

// Good — longer logic extracted
void AudioManager::RegisterCallbacks()
{
    Device.SetOnUnderrunCallback([this]() { HandleUnderrun(); });
}
```

---

## 10. Templates

### 10.1 Use Templates for Genuine Generalization

Templates should abstract over types that truly share the same logic.
Do not template a function just to avoid writing two similar functions — prefer overloads or
a base class if the implementations differ meaningfully.

### 10.2 Constrain with Concepts (C++20)

Always constrain template parameters with concepts or `static_assert`. Unconstrained templates
produce unreadable error messages.

```cpp
// Good — constrained
template <std::integral T>
T Clamp(T InValue, T InMin, T InMax)
{
    return std::max(InMin, std::min(InMax, InValue));
}

// Avoid — unconstrained
template <typename T>
T Clamp(T InValue, T InMin, T InMax) { ... }
```

### 10.3 Limit Template Depth

Avoid deeply nested or recursive template metaprogramming in application code.
Use `constexpr if` instead of template specialization where possible.

```cpp
// Good
template <typename T>
void Serialize(const T& InValue)
{
    if constexpr (std::is_integral_v<T>)
    {
        WriteInt(InValue);
    }
    else if constexpr (std::is_floating_point_v<T>)
    {
        WriteFloat(InValue);
    }
}
```

### 10.4 Explicit Instantiation for Compile Time

In large projects, use explicit template instantiation in `.cpp` files to reduce compile times
and keep template implementations out of headers.

```cpp
// Serializer.cpp
template class Serializer<int32_t>;
template class Serializer<float>;
template class Serializer<std::string>;
```

---

## 11. Concurrency & Thread Safety

### 11.1 Document Thread Ownership

Every class that is not thread-safe must say so in its header comment.
Every class designed for concurrent use must document which operations are safe to call from which threads.

```cpp
// NOT thread-safe. All methods must be called from the main thread.
class RenderQueue { ... };

// Thread-safe. All public methods may be called from any thread.
class WorkQueue { ... };
```

### 11.2 Protect Shared State Explicitly

Never access shared mutable state without synchronization.
Prefer keeping mutable state on a single thread and communicating via message passing or queues.

```cpp
class EventBus
{
public:
    void Publish(const Event& InEvent);
    void Subscribe(EventHandler InHandler);

private:
    std::mutex              Mutex;
    std::vector<EventHandler> Handlers;   // guarded by Mutex
};
```

### 11.3 Naming Guarded Members

When a member variable is only valid under a lock, note the guard in a comment:

```cpp
private:
    std::mutex              StateMutex;
    ConnectionState         State;          // guarded by StateMutex
    std::queue<Packet>      InboundQueue;   // guarded by StateMutex
```

### 11.4 Prefer `std::atomic` for Simple Flags

For single flags or counters shared across threads, prefer `std::atomic` over a mutex.

```cpp
std::atomic<bool>    bIsRunning  { true };
std::atomic<int32_t> ActiveTasks { 0 };
```

### 11.5 Avoid `std::async` Without Managing the Future

`std::async` returns a `std::future` that blocks on destruction. Discard it unintentionally
and your "async" call becomes synchronous.

```cpp
// Good — future is stored and managed
std::future<Result> Task = std::async(std::launch::async, DoHeavyWork, InData);

// Avoid — future is immediately destroyed, blocking here
std::async(std::launch::async, DoHeavyWork, InData);   // blocks!
```

---

## 12. Commenting Guidelines

### 12.1 Self-Documenting Code First

Code should read like prose. Comments explain **why**, not **what**.
If a comment restates what the code obviously does, delete it.

```cpp
// Avoid
Counter += 1;   // increment counter by 1

// Good — explains a non-obvious reason
// ALSA requires buffer size to be a power of two; round up to the next valid value.
BufferSize = NextPowerOfTwo(InRequestedSize);
```

### 12.2 API Documentation Comments

Public API — classes, public member functions, and any non-obvious types — must have
a documentation comment. Use a consistent style (Doxygen or plain `//`).

```cpp
/// Attempts to open the device at the given path.
/// Returns false and writes a human-readable reason to OutError if the device
/// cannot be opened (missing permissions, device busy, etc.).
[[nodiscard]] bool Open(const std::string& InDevicePath, std::string& OutError);
```

### 12.3 TODO / FIXME Format

Use a consistent format so they are grep-able and traceable.

```
// TODO(username): short description of what needs to be done
// FIXME(username): short description of the known bug or wrong behavior
// HACK(username): explains why this workaround exists and what should replace it
```

```cpp
// TODO(alice): Replace linear search with a hash lookup once the dataset exceeds 1000 entries.
// FIXME(bob): Clamp is missing — values above 1.0 cause distortion in the mixer.
// HACK(carol): Qt 5 does not emit resizeEvent on first show; force a layout pass here.
```

### 12.4 Comment Hygiene

- Delete comments when the code they describe changes.
- Never leave commented-out code in the repository. Use version control instead.

---

## 13. Class Layout & Grouping

### 13.1 Access Specifier Order

```
public → protected → private
```

Each specifier appears at most once. Do not interleave them.

### 13.2 Category Dividers

Use `// === Category ===` to divide a class into logical sections.
This is mandatory when the class body exceeds ~20 lines.

Each section is a **broad grouping** (Playback, Volume, Lifecycle, etc.).
Within a section, declarations are further divided into **small clusters** by a single blank line.
Items within the same cluster have **no blank line** between them.

The two-level hierarchy is:

```
// === Section ===        ← broad grouping, named with divider

ClusterA_Item1            ← tightly related, no blank lines within
ClusterA_Item2

ClusterB_Item1            ← different concern, separated by one blank line
ClusterB_Item2
ClusterB_Item3

// === Next Section ===
...
```

```cpp
class AudioManager
{
public:
    // === Lifecycle ===

    AudioManager();
    ~AudioManager();

    bool Initialize(const AudioConfig& InConfig);
    void Shutdown();

    // === Playback ===

    void Play(const std::string& InClipName);
    void Stop(const std::string& InClipName);
    void StopAll();

    void Pause(const std::string& InClipName);
    void Resume(const std::string& InClipName);

    // === Volume ===

    void  SetMasterVolume(float InVolume);
    float GetMasterVolume() const;

    void  SetChannelVolume(const std::string& InChannel, float InVolume);
    float GetChannelVolume(const std::string& InChannel) const;

protected:
    // === Overridable Callbacks ===

    virtual void OnClipStarted(const std::string& InClipName);
    virtual void OnClipFinished(const std::string& InClipName);

private:
    // === Internal Helpers ===

    AudioClip* FindClip(const std::string& InName) const;
    void       MixAndFlush();

    // === State ===

    float MasterVolume   = 1.0f;
    bool  bIsInitialized = false;

    // === Resources ===

    std::vector<std::unique_ptr<AudioClip>> Clips;
    std::unique_ptr<AudioDevice>            Device;
};
```

### 13.3 Vertical Spacing Rules Summary

| Relationship | Spacing |
|---|---|
| Between two sections (`=== A ===` → `=== B ===`) | Divided by the section header itself |
| Between two clusters within the same section | One blank line |
| Between items within the same cluster | No blank line |

```cpp
// === Playback ===
//                          ← blank line after section header (optional, for breathing room)
void Play(...);             ← cluster 1: playback control
void Stop(...);
void StopAll();
                            ← blank line between clusters
void Pause(...);            ← cluster 2: pause/resume
void Resume(...);
```

### 13.4 Construction Order

Member variables are initialized in the order they are **declared**, not the order listed in
the initializer list. Always declare members in the same order they must be initialized to
avoid subtle bugs.

```cpp
class Connection
{
private:
    // Declare in initialization order
    std::string     Host;       // initialized first
    uint16_t        Port;       // initialized second
    std::unique_ptr<Socket> Sock; // initialized last (may depend on Host/Port)
};
```

### 13.5 Prefer `= default` / `= delete`

Be explicit about compiler-generated special member functions.

```cpp
class FileHandle
{
public:
    FileHandle()                             = delete;   // must provide a path
    explicit FileHandle(const std::string& InPath);

    FileHandle(const FileHandle&)            = delete;   // non-copyable
    FileHandle& operator=(const FileHandle&) = delete;

    FileHandle(FileHandle&&)                 = default;  // movable
    FileHandle& operator=(FileHandle&&)      = default;

    ~FileHandle();
};
```
