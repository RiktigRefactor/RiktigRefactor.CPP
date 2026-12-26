# Move Static Member

Move Static Member moves a static member function or `constexpr` static data member to another class, or a namespace-scope function or `constexpr` variable to another namespace, and updates every reference:

## Before

```cpp
struct Order {
    static double total(const Order &self, int qty) { return self.quantity * qty * rate; }
};
double t = Order::total(order, 3);
```

## After (`--target Pricing`)

```cpp
struct Pricing {
  public:
    static double total(const Order &self, int qty) { return self.quantity * qty * Order::rate; }
};
double t = Pricing::total(order, 3);
```

The declaration moves to the end of the target class, under its current access specifier, or to the end of the target namespace's block in the same file.
An out-of-line definition stays where it is, with the target as its qualifier.
Names in the moved code that were found through the source's scope are qualified, so they still name the same declarations.
Together with Make Method Static, this moves a method to another class.

It refuses when, for example:

- the function has a role by convention, such as `begin` or `swap`, its body has code that conditional compilation skips, or it reads its own signature, as with `__PRETTY_FUNCTION__` or `std::source_location`;
- the target, or a base class of it, already has a member with that name (other than overloads that keep every call's choice);
- a call would choose another overload after the move;
- a variable is not `constexpr`, so when it is initialized would depend on where it is defined;
- the variable's initializer runs a conversion function, or a constructor as a conversion;
- only one of the source and the target is in an unnamed namespace, so each translation unit would no longer have its own copy, or would get one;
- a reference goes through an expression with an effect, such as `make().total()`;
- the moved code would not compile in the target, for example because it uses a private member of the source or a name declared after the target;
- the move is between a class and a namespace (not supported yet).

## Command

Move the static member at line 9, column 19 to the class `shop::Pricing`:

```shell
riktig-cpp move-static-member --workspace build/compile_commands.json --file src/order.h --at 9:19 --target shop::Pricing --experimental
```

See [the command line](command-line.md) for the options every command accepts.
