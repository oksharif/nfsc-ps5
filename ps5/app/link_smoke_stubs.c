/*
 * Isolated link-test stubs for the native PS5 entry point.
 *
 * These definitions exist only to prove that the PS5 linker can produce an
 * ELF with _start as its entry point. They are NOT runtime implementations
 * and must never be linked into the Carbon application.
 */
typedef void (*nfsc_exit_handler)(void);

void _init_env(void *arguments)
{
    (void)arguments;
}

int atexit(nfsc_exit_handler handler)
{
    (void)handler;
    return 0;
}

__attribute__((noreturn))
void exit(int status)
{
    (void)status;
    for (;;)
        __asm__ volatile("pause");
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return 0;
}
