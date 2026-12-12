#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define INPUT_FILE "/tmp/forth-test.in"
#define OUTPUT_FILE "/tmp/forth-test.out"

static char *program;
static int tests;
static int failures;

static int write_input(source)
char *source;
{
    FILE *file;

    file = fopen(INPUT_FILE, "w");
    if (file == NULL)
    {
        fprintf(stderr, "cannot open %s\n", INPUT_FILE);
        return 0;
    }
    fputs(source, file);
    fclose(file);
    return 1;
}

static int output_matches(expected)
char *expected;
{
    FILE *file;
    int expected_index;
    int actual;

    file = fopen(OUTPUT_FILE, "r");
    if (file == NULL)
        return 0;
    expected_index = 0;
    while ((actual = fgetc(file)) != EOF)
    {
        if (expected[expected_index] == '\0' ||
            actual != expected[expected_index])
        {
            fclose(file);
            return 0;
        }
        expected_index++;
    }
    fclose(file);
    return expected[expected_index] == '\0';
}

static void run_case(name, source, expected) char *name;
char *source;
char *expected;
{
    char command[160];

    tests++;
    if (!write_input(source))
    {
        failures++;
        return;
    }
    sprintf(command, "%s <%s >%s 2>&1", program, INPUT_FILE, OUTPUT_FILE);
    system(command);
    if (output_matches(expected))
    {
        printf("ok - %s\n", name);
    }
    else
    {
        printf("not ok - %s\n", name);
        failures++;
    }
}

int main(argc, argv)
int argc;
char **argv;
{
    if (argc != 2)
    {
        fprintf(stderr, "usage: %s forth-program\n", argv[0]);
        return 1;
    }
    program = argv[1];

    run_case("addition and output", "4 3 + . CR\n", "7 \n");
    run_case("subtraction", "4 9 - . CR\n", "-5 \n");
    run_case("multiplication", "6 7 * . CR\n", "42 \n");
    run_case("division truncates", "-7 3 / . CR\n", "-2 \n");
    run_case("modulus sign", "-7 3 MOD . CR\n", "-1 \n");
    run_case("divmod order", "8 3 /MOD . . CR\n", "2 2 \n");
    run_case("negation", "12 NEGATE . CR\n", "-12 \n");
    run_case("absolute value", "-12 ABS . CR\n", "12 \n");
    run_case("equality and inequality",
             "4 4 = . 4 5 <> . CR\n", "-1 -1 \n");
    run_case("ordered comparisons",
             "3 4 < . 4 3 > . CR\n", "-1 -1 \n");
    run_case("zero comparisons", "0 0= . -1 0< . CR\n", "-1 -1 \n");
    run_case("dup", "5 DUP * . CR\n", "25 \n");
    run_case("drop", "1 2 DROP . CR\n", "1 \n");
    run_case("swap", "1 2 SWAP . . CR\n", "1 2 \n");
    run_case("over", "1 2 OVER . . . CR\n", "1 2 1 \n");
    run_case("colon definition and call",
             ": square DUP * ; 9 square . CR\n", "81 \n");
    run_case("if true", ": choose IF 7 THEN ; 1 choose . CR\n", "7 \n");
    run_case("if false", ": choose IF 7 THEN 9 ; 0 choose . CR\n", "9 \n");
    run_case("nested control",
             ": nested DUP IF DUP IF 3 THEN 2 THEN DROP ; "
             "1 nested . . CR\n",
             "3 1 \n");
    run_case("begin until",
             ": count BEGIN DUP . 1 - DUP 0= UNTIL DROP ; 3 count CR\n",
             "3 2 1 \n");
    run_case("variable fetch and store",
             "VARIABLE n 41 n ! n @ 1 + . CR\n", "42 \n");
    run_case("emit space and string", "65 EMIT SPACE .\" ok\" CR\n", "A ok\n");
    run_case("comments and case folding",
             "( ignored ) 1 2 + \\ ignored\n.dummy\n",
             "error: unknown word .dummy\n");
    run_case("bye", ".\" before\" CR BYE .\" after\"\n", "before\n");
    run_case("stack underflow", "DROP\n", "error: stack underflow\n");
    run_case("stack overflow",
             "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 "
             "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 "
             "1 1 1 1 1 1 1 1 1 1 1 1 1 1 1\n",
             "error: stack overflow\n");
    run_case("division by zero", "1 0 /\n", "error: division by zero\n");
    run_case("minimum negate overflow",
             "-32768 NEGATE\n", "error: integer overflow\n");
    run_case("addition overflow", "32767 1 +\n", "error: integer overflow\n");
    run_case("multiplication overflow",
             "256 256 *\n", "error: integer overflow\n");
    run_case("division overflow",
             "-32768 -1 /\n", "error: integer overflow\n");
    run_case("integer out of range",
             "32768\n", "error: integer out of range\n");
    run_case("invalid variable address",
             "99 @\n", "error: invalid variable address\n");
    run_case("unknown word", "missing\n", "error: unknown word missing\n");
    run_case("unmatched then", ": bad THEN ;\n", "error: unmatched THEN\n");
    run_case("unmatched until", ": bad UNTIL ;\n", "error: unmatched UNTIL\n");
    run_case("unfinished if",
             ": bad 1 IF ;\n", "error: unfinished control structure\n");
    run_case("unfinished definition",
             ": bad 1\n", "error: unfinished definition\n");
    run_case("compiler error recovery",
             ": bad .\" leaked\" missing\n: good 1 ; good . CR\n",
             "error: unknown word missing\n1 \n");
    run_case("call depth", ": recurse recurse ; recurse\n",
             "error: call nesting overflow\n");

    system("rm -f /tmp/forth-test.in /tmp/forth-test.out");
    if (failures != 0)
    {
        printf("%d of %d tests failed\n", failures, tests);
        return 1;
    }
    printf("all %d tests passed\n", tests);
    return 0;
}
