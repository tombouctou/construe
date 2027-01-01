#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""gen_delete.py <classes>: a C++ program that deletes, casts and names objects of many classes through their bases.

FTLC picks the size, the operator delete, the offset of a cast and the type_info by the number of the class. The program
checks each of them itself and prints a sum, which must be the same with any compiler."""
import sys

n = int(sys.argv[1])
print(r'''#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <new>
#include <typeinfo>
static long errors, sum, live; static std::size_t want; static int own, want_own;
#define CHECK(c) do { if (!(c) && errors++ < 20) std::printf("line %d: %s\n", __LINE__, #c); } while (0)
void* operator new(std::size_t s) { live++; return std::malloc(s); }
void operator delete(void* p) noexcept { if (p) live--; std::free(p); }
void operator delete(void* p, std::size_t s) noexcept { if (want) CHECK(s == want); if (p) live--; std::free(p); }
struct Base { int b = 1; virtual ~Base() {} virtual int id() const { return -1; } };
struct Side { long s = 2; virtual ~Side() {} virtual int side() const { return -1; } };
struct Left : virtual Base { int l = 3; }; struct Right : virtual Base { int r = 4; };
template <class T, class B> void kill(B* p, int o) { want = sizeof(T); want_own = o; own = -1; delete p; CHECK(own == o); want = 0; }
''')
tests = []
for i in range(n):
    k = i % 7
    size = 8 * (i * 37 % 29 + 1)
    parent = {0: "Base", 1: "Base", 2: "Side, Base", 3: f"C{i - 2}", 4: "Base, Side", 5: "Left, Right", 6: f"C{i - 4}"}[k]
    bases = ", ".join("public " + b.strip() for b in parent.split(","))
    side = k in (2, 4) or k == 6
    own = i if k in (1, 4) else -1
    if k == 3: own = i - 2   # inherits the operator of its parent
    print(f"struct C{i} : {bases} {{ char d[{size}]; C{i}() {{ std::memset(d, {i % 100}, sizeof d); }} ~C{i}() override {{ sum += d[{size - 1}] + {i}; }}")
    print(f"  int id() const override {{ return {i}; }}" + (f" int side() const override {{ return {i}; }}" if side else ""))
    if k in (1, 4):
        print(f"  static void operator delete(void* p, std::size_t s) {{ own = {i}; CHECK(!want || s == want); live--; std::free(p); }}")
    print("};")
    other = f"CHECK(dynamic_cast<C{(i + 7) % n}*>(p) == nullptr); " if n > 7 else ""
    w = f"static void t{i}() {{ using T = C{i}; Base* p = new T; CHECK(p->id() == {i}); CHECK(typeid(*p) == typeid(T)); CHECK(dynamic_cast<void*>(p) == dynamic_cast<T*>(p));"
    w += f" {other}CHECK(!!dynamic_cast<Side*>(p) == {int(side)}); CHECK(!!dynamic_cast<Left*>(p) == {int(k == 5)}); kill<T>(p, {own});"
    if side:
        w += f" Side* q = new T; CHECK(q->side() == {i}); CHECK(typeid(*q) == typeid(T)); CHECK(dynamic_cast<Base*>(q)->id() == {i}); kill<T>(q, {own});"
    tests.append(w + " }")
print("\n".join(tests))
print("constexpr int folded() { struct A { int x = 1; constexpr virtual ~A() {} constexpr virtual int f() const { return 1; } };")
for i in range(6): print(f"  struct B{i} : A {{ int y[{i + 2}]{{}}; constexpr int f() const override {{ return {i + 2}; }} }};")
print("  int r = 0;" + "".join(f" {{ A* a = new B{i}; r = r * 10 + a->f(); delete a; }}" for i in range(6)) + " return r; }")
print("static_assert(folded() == 234567);")
print("int main() { for (int k = 0; k < 3; k++) {")
for i in range(n): print(f"  t{i}();")
print('''} std::printf("classes %d, sum %ld, live %ld, errors %ld\\n", ''' + str(n) + ''', sum, live, errors); return errors != 0 || live != 0; }''')
