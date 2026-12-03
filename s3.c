#include "s3.h"

void construct_shell_prompt(char shell_prompt[])
{
    char current[MAX_PATH_LEN];
    char short_path[MAX_PATH_LEN];
    char host[64];
    char *user = getenv("USER");
    char *home = getenv("HOME");
    char *shown = current;

    if (getcwd(current, sizeof(current)) == NULL) {
        perror("getcwd failed");
        return;
    }
    if(user == NULL){
        user = "user";
    }
    if(gethostname(host, sizeof(host)) < 0){
        strcpy(host, "host");
    }
    host[sizeof(host) - 1] = '\0';

    if(home != NULL && strlen(home) > 1){
        int hlen = strlen(home);
        if(strncmp(current, home, hlen) == 0 && (current[hlen] == '/' || current[hlen] == '\0')){
            snprintf(short_path, sizeof(short_path), "~%s", current + hlen);
            shown = short_path;
        }
    }

    snprintf(shell_prompt, MAX_PROMPT_LEN, "[%.30s@%.60s %.100s s3]$ ", user, host, shown);
}

void read_command_line(char line[], char lwd[])
{
    char shell_prompt[MAX_PROMPT_LEN];
    construct_shell_prompt(shell_prompt);
    printf("%s", shell_prompt);
    fflush(stdout);

    if(isatty(STDIN_FILENO)){
    if(edit_line(line, shell_prompt) < 0){
        printf("\n");
        exit(0);
    }
    return;
}

    if (fgets(line, MAX_LINE, stdin) == NULL)
    {
        printf("\n");
        exit(0);
    }
    line[strcspn(line, "\n")] = '\0';
}

void init_lwd(char lwd[]) {
    if (getcwd(lwd, MAX_PATH_LEN) == NULL){
        perror("getcwd failed");
        exit(1);
    }
}


int quote_mark(char *quote, char c){
    if(*quote == 0 && (c == '"' || c == '\'')){
        *quote = c;
        return 1;
    }
    if(*quote != 0 && c == *quote){
        *quote = 0;
        return 1;
    }
    return 0;
}

void parse_command(char line[], char *args[], int *argsc)
{
    int i = 0;
    *argsc = 0;

    while(line[i] != '\0' && *argsc < MAX_ARGS - 1){
        while(line[i] == ' '){
            i++;
        }
        if(line[i] == '\0'){
            break;
        }

        args[(*argsc)++] = &line[i];

        char quote = 0;
        int out = i;
        while(line[i] != '\0' && (quote != 0 || line[i] != ' ')){
            if(!quote_mark(&quote, line[i])){
                line[out++] = line[i];
            }
            i++;
        }

        int more = (line[i] != '\0');
        line[out] = '\0';
        if(more){
            i++;
        }
    }

    args[*argsc] = NULL;
}

int matching_bracket(char text[], int open){
    int depth = 0;
    char quote = 0;
    int len = strlen(text);

    for(int i=open; i<len; i++){
        if(quote_mark(&quote, text[i]) || quote != 0){
            continue;
        }
        if(text[i] == '('){
            depth++;
        }else if(text[i] == ')'){
            depth--;
            if(depth == 0){
                return i;
            }
        }
    }
    return -1;
}


int parse_stage(char text[], char *args[], int *argsc, char **inner){
    int open = 0;

    while(text[open] == ' '){
        open++; 
    }

    if(text[open] != '('){
        *inner = NULL;
        parse_command(text, args, argsc);
        return 0;
    }

    int close = matching_bracket(text, open);
    if(close == -1){
        fprintf(stderr, "syntax error, unbalanced brackets\n");
        return -1;
    }

    text[close] = '\0';          
    *inner = &text[open + 1];
    parse_command(&text[close + 1], args, argsc);   
    return 0;
}


int has_delim_at_depth0(char line[], char delim){
    int depth = 0;
    char quote = 0;
    int len = strlen(line);
    for(int i=0; i<len; i++){
        if(quote_mark(&quote, line[i]) || quote != 0){
            continue;
        }
        if(line[i] == '('){
            depth++;
        }else if(line[i] == ')'){
            depth--;
        }else if(line[i] == delim && depth == 0){
            return 1;
        }
    }
    return 0;
}

int split_at_depth0(char line[], char delim, char *pieces[], int max){
    int depth = 0;
    int count = 0;
    char quote = 0;
    int len = strlen(line);

    pieces[count++] = line;

    for(int i=0; i<len; i++){
        if(quote_mark(&quote, line[i]) || quote != 0){
            continue;
        }
        if(line[i] == '('){
            depth++;
        }else if(line[i] == ')'){
            depth--;
        }else if(line[i] == delim && depth == 0){
            if(count >= max){
                return -1;
            }
            line[i] = '\0';
            pieces[count++] = &line[i+1];
        }
    }
    return count;
}
int command_with_pipe(char line[]){
    return has_delim_at_depth0(line, '|');
}

int command_with_batch(char line[]) {
    return has_delim_at_depth0(line, ';');
}


int redirection_type(char *token){
    if(strcmp(token, ">") == 0){
        return REDIR_OUT;      
    }
    if(strcmp(token, ">>") == 0){
        return REDIR_APPEND;   
    }
    if(strcmp(token, "<") == 0){
        return REDIR_IN;        
    }
    return REDIR_NONE;
}

void apply_redirections(char *args[], int argsc){
    int first = -1;

    for(int i=0; i<argsc; i++){
        int op_type = redirection_type(args[i]);

        if(op_type != REDIR_NONE){
            if(i + 1 >= argsc){
                fprintf(stderr, "syntax error, bad redirection\n");
                exit(1);
            }
            apply_redirection(op_type, args[i+1]);
            if(first == -1){
                first = i;
            }
            i++;
        }
    }

    if(first != -1){
        args[first] = NULL;
    }
}

void apply_redirection(int op_type, char *name){
    int flags;
    int target;

    if(op_type == REDIR_OUT){
        flags = O_WRONLY | O_CREAT | O_TRUNC;
        target = STDOUT_FILENO;
    }else if(op_type == REDIR_APPEND){
        flags = O_WRONLY | O_CREAT | O_APPEND;
        target = STDOUT_FILENO;
    }else{
        flags = O_RDONLY;
        target = STDIN_FILENO;
    }

    int fd = open(name, flags, 0644);   
    if (fd < 0) { perror("open failed"); exit(1); }
    if (dup2(fd, target) < 0) { perror("dup2 failed"); exit(1); }
    close(fd);
}


void child(char *args[], int argsc)
{
    execvp(args[ARG_PROGNAME], args);

    perror("execvp failed");
    exit(1);
}

void child_subshell(char inner[]) {
    char shell_path[MAX_LINE];
    ssize_t n = readlink("/proc/self/exe", shell_path, sizeof(shell_path) - 1);
    if (n < 0) { perror("readlink failed"); exit(1); }
    shell_path[n] = '\0';

    char *argv[] = { shell_path, inner, NULL };
    execv(shell_path, argv);
    perror("execv failed");
    exit(1);
}

void exec_stage(char *args[], int argsc, char *inner){
    apply_redirections(args, argsc);

    if(inner != NULL && args[ARG_PROGNAME] != NULL){
        fprintf(stderr, "syntax error, unexpected text after brackets\n");
        exit(1);
    }
    if(inner == NULL && args[ARG_PROGNAME] == NULL){
        fprintf(stderr, "syntax error, empty command\n");
        exit(1);
    }

    if(inner != NULL){
        child_subshell(inner);
    }else if(strcmp(args[ARG_PROGNAME], "history") == 0){
        print_history();
        exit(0);
    }else{
        child(args, argsc);
    }

    if(inner != NULL){
        child_subshell(inner);
    }else{
        child(args, argsc);
    }
}

void launch_command(char unit[]){
    char *args[MAX_ARGS];
    int argsc;
    char *inner;

    if(parse_stage(unit, args, &argsc, &inner) < 0){
        return;
    }

    if(inner == NULL){
        if(argsc == 0) return;
        if(strcmp(args[ARG_PROGNAME], "exit") == 0){
            exit(0);   //the shell exits, not a child
        }
    }

    int pid = fork();
    if (pid < 0) {
        fprintf(stderr, "fork failed\n");
        return;
    }
    else if (pid == 0) {
        exec_stage(args, argsc, inner);
    }
    else {
        wait(NULL);   // parent reaps the child
    }
}


int history_path(char path[]){
    char *home = getenv("HOME");
    if(home == NULL){
        return -1;
    }
    snprintf(path, MAX_LINE, "%s/%s", home, HISTORY_FILE);
    return 0;
}

void history_add(char line[]){
    char path[MAX_LINE];

    if(line[strspn(line, " ")] == '\0'){
        return;
    }
    if(history_path(path) < 0){
        return;
    }
    char last[MAX_LINE];
    if(history_get(0, last) && strcmp(last, line) == 0){
        return;
    }
    FILE *f = fopen(path, "a");
    if(f == NULL){
        return;
    }
    fprintf(f, "%s\n", line);
    fclose(f);
}

int history_count(){
    char path[MAX_LINE];
    char buf[MAX_LINE];
    int number = 0;

    if(history_path(path) < 0){
        return 0;
    }
    FILE *f = fopen(path, "r");
    if(f == NULL){
        return 0;
    }
    while(fgets(buf, MAX_LINE, f) != NULL){
        number++;
    }
    fclose(f);
    return number;
}

void print_history(){
    char path[MAX_LINE];
    char buf[MAX_LINE];
    int number = 0;

    if(history_path(path) < 0){
        return;
    }
    FILE *f = fopen(path, "r");
    if(f == NULL){
        return;
    }
    while(fgets(buf, MAX_LINE, f) != NULL){
        number++;
        printf("%5d  %s", number, buf);
    }
    fclose(f);
}

void replace_line(char line[], int *len, char text[], char prompt[]){
    strncpy(line, text, MAX_LINE - 1);
    line[MAX_LINE - 1] = '\0';
    *len = strlen(line);
    printf("\r\033[K%s%s", prompt, line);
    fflush(stdout);
}

int history_get(int n, char out[]){
    char path[MAX_LINE];
    char buf[MAX_LINE];
    int found = 0;
    int number = 0;

    if(history_path(path) < 0){
        return 0;
    }
    FILE *f = fopen(path, "r");
    if(f == NULL){
        return 0;
    }
    while(fgets(buf, MAX_LINE, f) != NULL){
        number++;
        if(n == 0 || number == n){
            buf[strcspn(buf, "\n")] = '\0';
            strcpy(out, buf);
            found = 1;
            if(n != 0){
                break;
            }
        }
    }
    fclose(f);
    return found;
}


int edit_line(char line[], char prompt[]){
    struct termios saved;
    struct termios raw;
    char draft[MAX_LINE] = "";
    char old[MAX_LINE];
    char c;
    int len = 0;
    int status = 0;
    int total = history_count();
    int idx = total + 1;

    tcgetattr(STDIN_FILENO, &saved);
    raw = saved;
    raw.c_lflag &= ~(ICANON | ECHO | ISIG);
    tcsetattr(STDIN_FILENO, TCSADRAIN, &raw);

    line[0] = '\0';
    while(1){
        if(read(STDIN_FILENO, &c, 1) <= 0){
            status = -1;
            break;
        }

        if(c == '\n' || c == '\r'){
            printf("\n");
            break;
        }else if(c == 4){
            if(len == 0){
                status = -1;
                break;
            }
        }else if(c == 3){
            printf("^C\n");
            line[0] = '\0';
            break;
        }else if(c == 127 || c == 8){
            if(len > 0){
                len--;
                line[len] = '\0';
                printf("\b \b");
            }
        }else if(c == 27){
            char seq[2];
            if(read(STDIN_FILENO, &seq[0], 1) <= 0 || read(STDIN_FILENO, &seq[1], 1) <= 0){
                continue;
            }
            if(seq[0] == '['){
                if(seq[1] == 'A' && idx > 1){
                    if(idx == total + 1){
                        strcpy(draft, line);
                    }
                    idx--;
                    if(history_get(idx, old)){
                        replace_line(line, &len, old, prompt);
                    }
                }else if(seq[1] == 'B' && idx <= total){
                    idx++;
                    if(idx == total + 1){
                        replace_line(line, &len, draft, prompt);
                    }else if(history_get(idx, old)){
                        replace_line(line, &len, old, prompt);
                    }
                }else if(seq[1] >= '0' && seq[1] <= '9'){
                    read(STDIN_FILENO, &c, 1);
                }
            }
        }else if(c >= 32 && len < MAX_LINE - 1){
            line[len++] = c;
            line[len] = '\0';
            printf("%c", c);
        }
        fflush(stdout);
    }

    tcsetattr(STDIN_FILENO, TCSADRAIN, &saved);
    return status;
}

int is_cd(char line[]) {
    char copy[MAX_LINE];
    strncpy(copy, line, MAX_LINE - 1);
    copy[MAX_LINE - 1] = '\0';

    char *token = strtok(copy, " ");
    return (token != NULL && strcmp(token, "cd") == 0);

}

void run_cd(char *args[], int argsc, char lwd[]) {

    if (argsc == 0) return;
    if (argsc > 2) {
        fprintf(stderr, "cd: too many arguments\n");
        return;
    }
    char *destination;
    if (argsc == 1) {  //cd to home
        destination = getenv("HOME");
        if (destination == NULL) {
            fprintf(stderr, "cd: HOME not set\n");
            return;
        }
    } else if (strcmp(args[1], "-") == 0){ //cd to -
        destination = lwd;
    } else { //cd to specific location
        destination = args[1];
    }
    char current[MAX_PATH_LEN];
    if (getcwd(current, sizeof(current)) == NULL) {
        perror("getcwd failed");
        return;
    }

    if (chdir(destination) == -1) {
        perror("cd failed");
        return;
    } else {
        strcpy (lwd, current);
        return;
    }
}


int create_pipes(int pipes[][2], int n){
    for (int i = 0; i < n; i++)
    {
        if(pipe(pipes[i]) < 0){
            perror("pipe failed");
            close_all_pipes(pipes, i);   //close the ones already made
            return -1;
        }
    }
    return 0;
}

void close_all_pipes(int pipes[][2], int n){
    for (int i = 0; i < n; i++)
    {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
}

void connect_pipe_ends(int i, int count, int pipes[][2]){
    if (i > 0){
        dup2(pipes[i-1][0], STDIN_FILENO);
    }
    if (i < count - 1){
        dup2(pipes[i][1], STDOUT_FILENO);
    }
}

void wait_for_children(int n){
    for (int i = 0; i < n; i++)
    {
        wait(NULL);
    }
}

void launch_program_with_pipes(char line[]) {

    char *individual[MAX_ARGS];

    int count = split_at_depth0(line, '|', individual, MAX_ARGS);
    if(count < 0){
        fprintf(stderr, "too many commands in pipeline\n");
        return;
    }

    char *all_args[MAX_ARGS][MAX_ARGS];
    int all_argsc[MAX_ARGS];
    char *inner_text[MAX_ARGS];

    for (int i = 0; i < count; i++)
    {
        if(parse_stage(individual[i], all_args[i], &all_argsc[i], &inner_text[i]) < 0){
            return;
        }
    }

    int pipes[MAX_ARGS - 1][2];
    if(create_pipes(pipes, count - 1) < 0){
        return;
    }

    int started = 0;   //how many children actually got made
    for (int i = 0; i < count; i++)
    {
        int lp = fork();
        if (lp < 0) {
            fprintf(stderr, "fork failed\n");
            break;
        }
        else if (lp == 0) {
            connect_pipe_ends(i, count, pipes);
            close_all_pipes(pipes, count - 1);
            exec_stage(all_args[i], all_argsc[i], inner_text[i]);
        }
        started++;
    }

    close_all_pipes(pipes, count - 1);
    wait_for_children(started);
}


void launch_batch_commands(char line[], char lwd[]){
    char *individual[MAX_ARGS];
    int count = split_at_depth0(line, ';', individual, MAX_ARGS);
    if(count < 0){
        fprintf(stderr, "too many commands in batch\n");
        return;
    }

    for (int i = 0; i < count; i++) {
        run_unit(individual[i], lwd);
    }
}


void run_unit(char unit[], char lwd[]){
    char *args[MAX_ARGS];
    int argsc;

    if(is_cd(unit)){
        parse_command(unit, args, &argsc);
        run_cd(args, argsc, lwd);
    }else if(command_with_pipe(unit)){
        launch_program_with_pipes(unit);
    }else{
        launch_command(unit);
    }
}

//a whole line
void run_line(char line[], char lwd[]){
    if(command_with_batch(line)){
        launch_batch_commands(line, lwd);
    }else{
        run_unit(line, lwd);
    }
}
