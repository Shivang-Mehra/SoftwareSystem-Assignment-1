#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>

//limits
#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_PROMPT_LEN 256
#define ARG_PROGNAME 0
#define MAX_PATH_LEN (MAX_PROMPT_LEN - 8)

//home folder for history
#define HISTORY_FILE ".s3_history"

//redirection type
#define REDIR_NONE 0
#define REDIR_OUT 1
#define REDIR_APPEND 2
#define REDIR_IN 3

//prompt and input
void construct_shell_prompt(char shell_prompt[]);
void read_command_line(char line[], char lwd[]);
void init_lwd(char lwd[]);

//parsing a command
void parse_command(char line[], char *args[], int *argsc);
int quote_mark(char *quote, char c);
int matching_bracket(char text[], int open);
int parse_stage(char text[], char *args[], int *argsc, char **inner);

//splitting (; and |)
int has_delim_at_depth0(char line[], char delim);
int split_at_depth0(char line[], char delim, char *pieces[], int max);
int command_with_pipe(char line[]);
int command_with_batch(char line[]);

//redirection (< > >>)
int redirection_type(char *token);
void apply_redirections(char *args[], int argsc);
void apply_redirection(int op_type, char *name);

//running a command
void child(char *args[], int argsc);
void child_subshell(char inner[]);
void exec_stage(char *args[], int argsc, char *inner);
void launch_command(char unit[]);

//cd
int is_cd(char line[]);
void run_cd(char *args[], int argsc, char lwd[]);

//pipes
int create_pipes(int pipes[][2], int n);
void close_all_pipes(int pipes[][2], int n);
void connect_pipe_ends(int i, int count, int pipes[][2]);
void wait_for_children(int n);
void launch_program_with_pipes(char line[]);

//batches (;) 
void launch_batch_commands(char line[], char lwd[]);
void run_unit(char unit[], char lwd[]);
void run_line(char line[], char lwd[]);

//history 
int history_path(char path[]);
void history_add(char line[]);
void print_history();
int history_get(int n, char out[]);
int history_count();
void replace_line(char line[], int *len, char text[], char prompt[]);
int edit_line(char line[], char prompt[]);