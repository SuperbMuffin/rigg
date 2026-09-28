# Rigg Monorepo

This repository contains the full Rigg language toolchain.

It is split into:

- `riggc` - compiler
- `rigg` - CLI and project orchestration tool
- `core` - standard library for the Rigg language
- `examples` - examples of Rigg being used
- `runtime` - The runtime functions for Rigg

Check the READMEs for more information on each component and how to use it.

<details>
<summary>
  
## Basic Overview and Examples

</summary>

### Philosophy 

The `rigg` language's goal is to make **a project as easily scannable and understandable as possible**. It accomplishes this through the `project.meta` dependency tree as well as `concepts`.

### What is a concept?
A concept is a folder containing `.fn` and `.impl` files. Each `.fn` file is a public function accessible by other concepts, e.g., the main concept. Inside the `.fn` files, **one** function must be defined with the name of the file; e.g., `add.fn` needs `add` to be a function; otherwise, a compilation error is thrown. In `.impl` files, on the other hand, all defined functions are accessible by the concept exclusively. Putting this all together, it could look like:
```
main.fn
math/
  add.fn
  sub.fn
  normalize.impl
```
Then main.fn can call `add` and `sub` but not what `normalize` defines. `main.fn` is special because it's the entry point, but it is also a concept like the rest.

### `project.meta` and `project.toml`???
Both sound like the same thing but serve a different purpose in the project. Beginning with `project.toml`, it defines all the project's metadata, e.g., the compilation details.

`project.meta` describes the relationships of concepts to each other. It will tell you what depends on what and how to think about the codebase. Sticking to our basic `math/` example, a `project.meta` could look like this:
```
math

main:
-> math
```
That communicates that `math` doesn't depend on anything, but `main` requires `math`. Circular dependencies are not allowed.

### Core library
The core library contains branches like `core_io` and `core_str`.It provides functions like `println` and `concat`, these are helpful for creating programs. Core libraries are written in `rigg` and are concepts. To include core libraries inside of your projects, run `rigg add core_XXXX`

### Examples and Syntax
Since the language is always adapting, refer to [examples/README.md](./examples/README.md) for more advanced examples. Also check out [riggc/README.md](./riggc/README.md) for an in-depth description of all available features and a more detailed syntax explanation.

Calculator written in rigg:
```
fn main()
{
  let a: str = core_io::input("First Num: ");
  let op: str = core_io::input("Operation: ");
  let b: str = core_io::input("Second Num: ");

  if (op == "+")
  {
    let result: str = ((a as f32) + (b as f32)) as str;
    let msg: str = core_str::concat("Result: ", result);
    core_io::println(msg);
  }
  
  else if (op == "-")
  {
    let result: str = ((a as f32) - (b as f32)) as str;
    let msg: str = core_str::concat("Result: ", result);
    core_io::println(msg);
  }

  else if (op == "*")
  {
    let result: str = ((a as f32) * (b as f32)) as str;
    let msg: str = core_str::concat("Result: ", result);
    core_io::println(msg);
  }

  else if (op == "/")
  {
    let result: str = ((a as f32) / (b as f32)) as str;
    let msg: str = core_str::concat("Result: ", result);
    core_io::println(msg);
  }
  else
  {
    core_io::println("Input a real operator");
  }

}
```
This code relies on the core concepts, `core_io` and `core_str`. Check out [this](./examples/calc/) for the full Project file with the required boilerplate.
</details>


> [!IMPORTANT]
> Unlike everything else in this repo, the `riggc` compiler is licensed under the `MPL-2.0` license while everything else is under the MIT license.
