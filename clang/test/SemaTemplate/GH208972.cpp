// RUN: %clang_cc1 -std=c++20 -verify %s
// expected-no-diagnostics

// https://github.com/llvm/llvm-project/issues/208972
// Regression test: a concept whose signature has a template template parameter
// whose non-type parameter's type names an earlier type parameter
// (`template <Kind> typename`). When such a template template parameter occurs
// in an atomic constraint but the referenced type parameter (`Kind`) does not
// occur elsewhere in that atomic, buildParameterMapping used to drop `Kind` from
// the mapping and renumber the remaining parameters, so `Kind` (referenced from
// the template template parameter's own parameter list) resolved to the wrong
// mapped argument and tripped an assertion in TransformTemplateTypeParmType
// ("Template argument kind mismatch") during constraint checking.

template <class A, class B>
concept same_as = __is_same(A, B);

template <class T>
concept EnumT = __is_enum(T);

template <class Kind, Kind... Ks>
struct Seq {
  static constexpr auto apply(auto fn) { return fn.template operator()<Ks...>(); }
};

enum class E { A, B };

template <class Kind> struct SeqFor;
template <> struct SeqFor<E> { using type = Seq<E, E::A, E::B>; };
template <class Kind> constexpr auto kSeq = typename SeqFor<Kind>::type{};

template <template <auto> class F, template <auto> class S>
struct DiffTmpl { static constexpr bool value = true; };
template <template <auto> class V>
struct DiffTmpl<V, V> { static constexpr bool value = false; };

// First/Second are template template parameters whose non-type parameter's type
// is the earlier type parameter Kind. In the atomic `DiffTmpl<First, Second>`,
// Kind does not appear directly -- only via First/Second's signatures.
template <class Kind, template <Kind> class First, template <Kind> class Second>
concept EquivKind =
    DiffTmpl<First, Second>::value &&
    kSeq<Kind>.apply([]<Kind... Ks>() { return (same_as<First<Ks>, Second<Ks>> && ...); });

template <E> struct A1 { int x; };
template <E> struct A2 { long y; };
template <E K> using A1alias = A1<K>;

// The constraint must compile and be evaluated correctly.
static_assert(EquivKind<E, A1, A2> == false); // distinct types per Kind
static_assert(EquivKind<E, A1, A1> == false); // same template -> DiffTmpl false
static_assert(EquivKind<E, A1, A1alias> == true);

// Also exercise it through a constrained converting constructor checked via
// __is_constructible.
template <EnumT Kind, template <Kind> class Value>
struct Variant {
  Variant() = default;
  template <template <Kind> class Other>
  Variant(Variant<Kind, Other>) requires EquivKind<Kind, Value, Other> {}
};

static_assert(__is_constructible(Variant<E, A1>, Variant<E, A1> &));
