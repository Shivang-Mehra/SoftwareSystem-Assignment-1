#include "s3.h"

int main(int argc, char *argv[]){
    char line[MAX_LINE];
    char lwd[MAX_PATH_LEN];   //last working directory, for cd -

    init_lwd(lwd);

    //started as a subshell, run argv[1] then exit (no prompt)
    if(argc > 1){
        strncpy(line, argv[1], MAX_LINE - 1);
        line[MAX_LINE - 1] = '\0';
        run_line(line, lwd);
        return 0;
    }

    while (1) {
        read_command_line(line, lwd);
        history_add(line);

        run_line(line, lwd);
    }

    return 0;
}
