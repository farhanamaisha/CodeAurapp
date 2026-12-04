int main(void) {
    char name[16] = "Ada";
    char inferred[] = "Zed";
    char quote[] = "say \"hi\"";
    char *greeting = "Hello";
    char *message;
    message = "Welcome";

    printf("%s %s\n", greeting, name);
    printf("%s %s\n", inferred, message);
    printf("%s\n", quote);

    name[0] = 'E';
    printf("%s\n", name);

    char input[16];
    scanf("%15s", input);
    printf("%s\n", input);
    return 0;
}
