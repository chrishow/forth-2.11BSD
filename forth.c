#include <stdio.h>
#include <ctype.h>
#include <string.h>

#define STACK_SIZE 64
#define MAX_LINE 160
#define MAX_WORDS 32
#define NAME_SIZE 16
#define MAX_CODE 512
#define MAX_TEXT 512
#define MAX_VARS 32
#define CONTROL_SIZE 16
#define MAX_CALL_DEPTH 16

#define OP_LITERAL 1
#define OP_CALL 2
#define OP_IF 3
#define OP_UNTIL 4
#define OP_PRINT 5
#define P_ADD 6
#define P_SUB 7
#define P_MUL 8
#define P_DIV 9
#define P_MOD 10
#define P_DIVMOD 11
#define P_NEGATE 12
#define P_ABS 13
#define P_EQUAL 14
#define P_NOT_EQUAL 15
#define P_LESS 16
#define P_GREATER 17
#define P_ZERO_EQUAL 18
#define P_ZERO_LESS 19
#define P_DUP 20
#define P_DROP 21
#define P_SWAP 22
#define P_OVER 23
#define P_FETCH 24
#define P_STORE 25
#define P_DOT 26
#define P_EMIT 27
#define P_SPACE 28
#define P_CR 29
#define P_BYE 30

#define WORD_COLON 1
#define WORD_VARIABLE 2

#define CTRL_IF 1
#define CTRL_BEGIN 2

#define EXPECT_NONE 0
#define EXPECT_COLON_NAME 1
#define EXPECT_VARIABLE_NAME 2

struct word
{
    char name[NAME_SIZE];
    int kind;
    int start;
    int length;
    int address;
};

struct control_entry
{
    int kind;
    int position;
};

static int stack[STACK_SIZE];
static int stack_top;
static int code[MAX_CODE];
static int code_top;
static char text[MAX_TEXT];
static int text_top;
static int variables[MAX_VARS];
static int variable_count;
static struct word words[MAX_WORDS];
static int word_count;
static struct control_entry controls[CONTROL_SIZE];
static int control_top;
static char input[MAX_LINE];
static int input_position;
static int defining;
static int defining_word;
static int definition_start;
static int definition_text_start;
static int expect_name;
static int failed;
static int call_depth;
static int bye;

static char *primitive_names[] = {
    "",
    "",
    "",
    "",
    "",
    "",
    "+",
    "-",
    "*",
    "/",
    "MOD",
    "/MOD",
    "NEGATE",
    "ABS",
    "=",
    "<>",
    "<",
    ">",
    "0=",
    "0<",
    "DUP",
    "DROP",
    "SWAP",
    "OVER",
    "@",
    "!",
    ".",
    "EMIT",
    "SPACE",
    "CR",
    "BYE"};

static int string_equal(a, b)
char *a;
char *b;
{
    while (*a != '\0' && *b != '\0')
    {
        if (toupper((int)*a) != toupper((int)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int push(value)
int value;
{
    if (stack_top >= STACK_SIZE)
    {
        fprintf(stderr, "error: stack overflow\n");
        failed = 1;
        return 0;
    }
    stack[stack_top++] = value;
    return 1;
}

static int pop(value)
int *value;
{
    if (stack_top == 0)
    {
        fprintf(stderr, "error: stack underflow\n");
        failed = 1;
        return 0;
    }
    *value = stack[--stack_top];
    return 1;
}

static int primitive_by_name(name)
char *name;
{
    int primitive;

    for (primitive = P_ADD; primitive <= P_BYE; primitive++)
    {
        if (string_equal(name, primitive_names[primitive]))
            return primitive;
    }
    return 0;
}

static int word_by_name(name)
char *name;
{
    int index;

    for (index = word_count - 1; index >= 0; index--)
    {
        if (string_equal(name, words[index].name))
            return index;
    }
    return -1;
}

static int parse_number(token, value)
char *token;
int *value;
{
    char *current;
    long number;
    int negative;

    current = token;
    negative = 0;
    if (*current == '-' || *current == '+')
    {
        negative = *current == '-';
        current++;
        if (*current == '\0')
            return 0;
    }
    number = 0;
    while (*current != '\0')
    {
        if (!isdigit((int)*current))
            return 0;
        number = number * 10 + (*current - '0');
        if ((!negative && number > 32767L) ||
            (negative && number > 32768L))
            return -1;
        current++;
    }
    if (negative)
        number = -number;
    *value = (int)number;
    return 1;
}

static int checked_result(number)
long number;
{
    if (number < -32768L || number > 32767L)
    {
        fprintf(stderr, "error: integer overflow\n");
        failed = 1;
        return 0;
    }
    return push((int)number);
}

static int execute_primitive(primitive)
int primitive;
{
    int first;
    int second;
    int address;
    long result;
    long remainder;

    switch (primitive)
    {
    case P_ADD:
        if (!pop(&second) || !pop(&first))
            return 0;
        return checked_result((long)first + (long)second);
    case P_SUB:
        if (!pop(&second) || !pop(&first))
            return 0;
        return checked_result((long)first - (long)second);
    case P_MUL:
        if (!pop(&second) || !pop(&first))
            return 0;
        return checked_result((long)first * (long)second);
    case P_DIV:
    case P_MOD:
    case P_DIVMOD:
        if (!pop(&second) || !pop(&first))
            return 0;
        if (second == 0)
        {
            fprintf(stderr, "error: division by zero\n");
            failed = 1;
            return 0;
        }
        if (first == -32768 && second == -1)
        {
            fprintf(stderr, "error: integer overflow\n");
            failed = 1;
            return 0;
        }
        result = (long)first / (long)second;
        remainder = (long)first % (long)second;
        if (primitive == P_DIVMOD)
            return push((int)remainder) && push((int)result);
        if (primitive == P_MOD)
            return push((int)remainder);
        return push((int)result);
    case P_NEGATE:
        if (!pop(&first))
            return 0;
        return checked_result(-(long)first);
    case P_ABS:
        if (!pop(&first))
            return 0;
        if (first < 0)
            return checked_result(-(long)first);
        return push(first);
    case P_EQUAL:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(first == second ? -1 : 0);
    case P_NOT_EQUAL:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(first != second ? -1 : 0);
    case P_LESS:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(first < second ? -1 : 0);
    case P_GREATER:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(first > second ? -1 : 0);
    case P_ZERO_EQUAL:
        if (!pop(&first))
            return 0;
        return push(first == 0 ? -1 : 0);
    case P_ZERO_LESS:
        if (!pop(&first))
            return 0;
        return push(first < 0 ? -1 : 0);
    case P_DUP:
        if (!pop(&first))
            return 0;
        return push(first) && push(first);
    case P_DROP:
        return pop(&first);
    case P_SWAP:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(second) && push(first);
    case P_OVER:
        if (!pop(&second) || !pop(&first))
            return 0;
        return push(first) && push(second) && push(first);
    case P_FETCH:
        if (!pop(&address))
            return 0;
        if (address < 0 || address >= variable_count)
        {
            fprintf(stderr, "error: invalid variable address\n");
            failed = 1;
            return 0;
        }
        return push(variables[address]);
    case P_STORE:
        if (!pop(&address) || !pop(&first))
            return 0;
        if (address < 0 || address >= variable_count)
        {
            fprintf(stderr, "error: invalid variable address\n");
            failed = 1;
            return 0;
        }
        variables[address] = first;
        return 1;
    case P_DOT:
        if (!pop(&first))
            return 0;
        printf("%d ", first);
        return 1;
    case P_EMIT:
        if (!pop(&first))
            return 0;
        putchar(first);
        return 1;
    case P_SPACE:
        putchar(' ');
        return 1;
    case P_CR:
        putchar('\n');
        return 1;
    case P_BYE:
        bye = 1;
        return 1;
    }
    fprintf(stderr, "error: invalid primitive\n");
    failed = 1;
    return 0;
}

static int execute_definition(index)
int index;
{
    int pc;
    int operation;
    int operand;
    int condition;
    int text_position;
    int text_length;
    int saved_depth;

    if (call_depth >= MAX_CALL_DEPTH)
    {
        fprintf(stderr, "error: call nesting overflow\n");
        failed = 1;
        return 0;
    }
    saved_depth = call_depth++;
    pc = words[index].start;
    while (pc < words[index].start + words[index].length && !failed && !bye)
    {
        operation = code[pc++];
        if (operation == OP_LITERAL)
        {
            operand = code[pc++];
            if (!push(operand))
                break;
        }
        else if (operation == OP_CALL)
        {
            operand = code[pc++];
            if (!execute_definition(operand))
                break;
        }
        else if (operation == OP_IF)
        {
            operand = code[pc++];
            if (!pop(&condition))
                break;
            if (condition == 0)
                pc = operand;
        }
        else if (operation == OP_UNTIL)
        {
            operand = code[pc++];
            if (!pop(&condition))
                break;
            if (condition == 0)
                pc = operand;
        }
        else if (operation == OP_PRINT)
        {
            text_position = code[pc++];
            text_length = code[pc++];
            while (text_length-- > 0)
                putchar(text[text_position++]);
        }
        else if (!execute_primitive(operation))
        {
            break;
        }
    }
    call_depth = saved_depth;
    return !failed;
}

static int emit(value)
int value;
{
    if (code_top >= MAX_CODE)
    {
        fprintf(stderr, "error: definition too long\n");
        failed = 1;
        return 0;
    }
    code[code_top++] = value;
    return 1;
}

static void abort_definition()
{
    if (defining_word >= 0 && defining_word == word_count - 1)
        word_count--;
    code_top = definition_start;
    text_top = definition_text_start;
    defining = 0;
    defining_word = -1;
    control_top = 0;
    expect_name = EXPECT_NONE;
}

static int begin_definition(name)
char *name;
{
    int value;

    if (word_count >= MAX_WORDS)
    {
        fprintf(stderr, "error: dictionary full\n");
        failed = 1;
        return 0;
    }
    if ((value = parse_number(name, &value)) != 0 || !*name)
    {
        fprintf(stderr, "error: invalid definition name\n");
        failed = 1;
        return 0;
    }
    if (strlen(name) >= NAME_SIZE)
    {
        fprintf(stderr, "error: word name too long\n");
        failed = 1;
        return 0;
    }
    strcpy(words[word_count].name, name);
    words[word_count].kind = WORD_COLON;
    words[word_count].start = code_top;
    words[word_count].length = 0;
    defining_word = word_count;
    word_count++;
    definition_start = code_top;
    definition_text_start = text_top;
    defining = 1;
    control_top = 0;
    return 1;
}

static int define_variable(name)
char *name;
{
    int value;

    if (word_count >= MAX_WORDS || variable_count >= MAX_VARS)
    {
        fprintf(stderr, "error: dictionary or variable space full\n");
        failed = 1;
        return 0;
    }
    if ((value = parse_number(name, &value)) != 0 || !*name)
    {
        fprintf(stderr, "error: invalid variable name\n");
        failed = 1;
        return 0;
    }
    if (strlen(name) >= NAME_SIZE)
    {
        fprintf(stderr, "error: word name too long\n");
        failed = 1;
        return 0;
    }
    strcpy(words[word_count].name, name);
    words[word_count].kind = WORD_VARIABLE;
    words[word_count].address = variable_count;
    variables[variable_count++] = 0;
    word_count++;
    return 1;
}

static int push_control(kind, position)
int kind;
int position;
{
    if (control_top >= CONTROL_SIZE)
    {
        fprintf(stderr, "error: control nesting too deep\n");
        failed = 1;
        return 0;
    }
    controls[control_top].kind = kind;
    controls[control_top].position = position;
    control_top++;
    return 1;
}

static int print_string(immediate)
int immediate;
{
    int start;
    int length;

    while (input_position < MAX_LINE &&
           isspace((int)input[input_position]))
        input_position++;
    start = text_top;
    length = 0;
    while (input_position < MAX_LINE && input[input_position] != '\0' &&
           input[input_position] != '"')
    {
        if (text_top >= MAX_TEXT)
        {
            fprintf(stderr, "error: text space full\n");
            failed = 1;
            return 0;
        }
        text[text_top++] = input[input_position++];
        length++;
    }
    if (input[input_position] != '"')
    {
        text_top = start;
        fprintf(stderr, "error: unterminated string\n");
        failed = 1;
        return 0;
    }
    input_position++;
    if (immediate)
    {
        fwrite(text + start, 1, length, stdout);
        text_top = start;
        return 1;
    }
    return emit(OP_PRINT) && emit(start) && emit(length);
}

static int compile_token(token)
char *token;
{
    int index;
    int primitive;
    int value;
    int position;
    int result;

    if (string_equal(token, ".\""))
        return print_string(0);
    if (string_equal(token, "IF"))
    {
        position = code_top;
        return emit(OP_IF) && emit(0) && push_control(CTRL_IF, position);
    }
    if (string_equal(token, "THEN"))
    {
        if (control_top == 0 || controls[control_top - 1].kind != CTRL_IF)
        {
            fprintf(stderr, "error: unmatched THEN\n");
            failed = 1;
            return 0;
        }
        code[controls[--control_top].position + 1] = code_top;
        return 1;
    }
    if (string_equal(token, "BEGIN"))
        return push_control(CTRL_BEGIN, code_top);
    if (string_equal(token, "UNTIL"))
    {
        if (control_top == 0 ||
            controls[control_top - 1].kind != CTRL_BEGIN)
        {
            fprintf(stderr, "error: unmatched UNTIL\n");
            failed = 1;
            return 0;
        }
        position = controls[--control_top].position;
        return emit(OP_UNTIL) && emit(position);
    }
    if (string_equal(token, ";"))
    {
        if (control_top != 0)
        {
            fprintf(stderr, "error: unfinished control structure\n");
            failed = 1;
            return 0;
        }
        words[defining_word].length = code_top - definition_start;
        defining = 0;
        defining_word = -1;
        expect_name = EXPECT_NONE;
        return 1;
    }
    if (string_equal(token, ":"))
    {
        fprintf(stderr, "error: nested colon definition\n");
        failed = 1;
        return 0;
    }
    if (string_equal(token, "VARIABLE"))
    {
        fprintf(stderr, "error: VARIABLE outside interpretation\n");
        failed = 1;
        return 0;
    }
    index = word_by_name(token);
    if (index >= 0)
    {
        if (words[index].kind == WORD_VARIABLE)
            return emit(OP_LITERAL) && emit(words[index].address);
        return emit(OP_CALL) && emit(index);
    }
    primitive = primitive_by_name(token);
    if (primitive)
        return emit(primitive);
    result = parse_number(token, &value);
    if (result == 1)
        return emit(OP_LITERAL) && emit(value);
    if (result == -1)
        fprintf(stderr, "error: integer out of range\n");
    else
        fprintf(stderr, "error: unknown word %s\n", token);
    failed = 1;
    return 0;
}

static int interpret_token(token)
char *token;
{
    int index;
    int primitive;
    int value;
    int result;

    if (string_equal(token, ":"))
    {
        expect_name = EXPECT_COLON_NAME;
        return 1;
    }
    if (string_equal(token, "VARIABLE"))
    {
        expect_name = EXPECT_VARIABLE_NAME;
        return 1;
    }
    if (string_equal(token, ".\""))
        return print_string(1);
    if (string_equal(token, "IF") || string_equal(token, "THEN") ||
        string_equal(token, "BEGIN") || string_equal(token, "UNTIL") ||
        string_equal(token, ";"))
    {
        fprintf(stderr, "error: control word while interpreting\n");
        failed = 1;
        return 0;
    }
    index = word_by_name(token);
    if (index >= 0)
    {
        if (words[index].kind == WORD_VARIABLE)
            return push(words[index].address);
        return execute_definition(index);
    }
    primitive = primitive_by_name(token);
    if (primitive)
        return execute_primitive(primitive);
    result = parse_number(token, &value);
    if (result == 1)
        return push(value);
    if (result == -1)
        fprintf(stderr, "error: integer out of range\n");
    else
        fprintf(stderr, "error: unknown word %s\n", token);
    failed = 1;
    return 0;
}

static int next_token(token)
char *token;
{
    int length;
    int character;

    while (1)
    {
        while (input_position < MAX_LINE && input[input_position] != '\0' &&
               isspace((int)input[input_position]))
            input_position++;
        if (input[input_position] == '\0' || input_position >= MAX_LINE)
            return 0;
        character = input[input_position];
        if (character == '\\')
        {
            input_position = (int)strlen(input);
            return 0;
        }
        if (character == '(')
        {
            input_position++;
            while (input[input_position] != '\0' && input[input_position] != ')')
                input_position++;
            if (input[input_position] == ')')
                input_position++;
            continue;
        }
        break;
    }
    length = 0;
    while (input_position < MAX_LINE && input[input_position] != '\0' &&
           !isspace((int)input[input_position]))
    {
        if (length < MAX_LINE - 1)
            token[length++] = input[input_position];
        input_position++;
    }
    token[length] = '\0';
    return 1;
}

static void process_line()
{
    char token[MAX_LINE];

    while (next_token(token) && !bye && !failed)
    {
        if (expect_name == EXPECT_COLON_NAME)
        {
            expect_name = EXPECT_NONE;
            if (!begin_definition(token))
                continue;
        }
        else if (expect_name == EXPECT_VARIABLE_NAME)
        {
            expect_name = EXPECT_NONE;
            define_variable(token);
        }
        else if (defining)
        {
            compile_token(token);
        }
        else
        {
            interpret_token(token);
        }
    }
}

int main()
{
    defining_word = -1;
    while (!bye && fgets(input, MAX_LINE, stdin) != NULL)
    {
        input_position = 0;
        failed = 0;
        process_line();
        if (failed)
        {
            stack_top = 0;
            if (defining)
                abort_definition();
            expect_name = EXPECT_NONE;
        }
    }
    if ((defining || expect_name != EXPECT_NONE) && !bye)
        fprintf(stderr, "error: unfinished definition\n");
    return 0;
}
