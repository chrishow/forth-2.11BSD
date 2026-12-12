# forth-2.11BSD

A small Forth interpreter written in K&R C for a PDP-11 running 2.11BSD.

This is a deliberately limited interpreter rather than a complete Forth system. It is small enough to experiment with on real PDP-11 hardware and includes the pieces needed for a useful starting point: integer arithmetic, a dictionary, colon definitions, variables, and simple conditionals and loops.

## Building

On 2.11BSD, run:

```sh
make
```

This produces `forth`. Start it with:

```sh
./forth
```

The interpreter reads source from standard input, so a program can also be placed in a file:

```sh
./forth < program.fth
```

There is no interactive prompt. Input is processed line by line, and `BYE` exits the interpreter.

## Tests

Run the test suite with:

```sh
make test
```

The tests cover the built-in words, colon definitions, control structures, variables, output, parser errors, stack errors, and 16-bit arithmetic overflow.

## Example

```forth
: square  DUP * ;
: count   BEGIN DUP . 1 - DUP 0= UNTIL DROP ;

5 square . CR
3 count CR
```

This prints:

```text
25
3 2 1
```

## Words available

- Arithmetic: `+`, `-`, `*`, `/`, `MOD`, `/MOD`, `NEGATE`, `ABS`
- Comparisons: `=`, `<>`, `<`, `>`, `0=`, `0<`
- Stack: `DUP`, `DROP`, `SWAP`, `OVER`
- Variables: `VARIABLE`, `@`, `!`
- Compilation: `:`, `;`, `IF`, `THEN`, `BEGIN`, `UNTIL`
- Output: `.`, `EMIT`, `SPACE`, `CR`, `." ..."`
- Other: `BYE`, `( ... )` comments, and `\` line comments

Words are case-insensitive. Integers and arithmetic results are limited to the signed 16-bit range, `-32768` through `32767`.

## Limits

The interpreter uses fixed-size buffers because it is intended for a small PDP-11 system. It currently has a 64-cell data stack, a 32-word dictionary, 32 variables, 512 cells of compiled code, and 512 bytes of stored string text. These limits are defined near the top of `forth.c` and can be adjusted if there is enough memory available.

This is not an ANS Forth implementation, and there is no `ELSE`, separate return stack, file access, or standard Forth outer interpreter beyond the subset shown here.

## Portability

The source is written in K&R C. In particular, it avoids C99 features and anything requiring wider integer types, so it can be compiled with the older C compiler supplied by 2.11BSD.

## License

See [LICENSE](LICENSE).
