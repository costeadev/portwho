#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

typedef struct {
    int *items;
    size_t len;
    size_t cap;
} List;

List *list_create(size_t init_cap) {
    List *list = malloc(sizeof(List));

    list->items = malloc(sizeof(int) * init_cap);
    list->len = 0;
    list->cap = init_cap;

    return list;
}

void list_add(List *list, int item) {
    if (list->len == list->cap) {
        list->cap *= 2;
        list->items = realloc(list->items, sizeof(int) * list->cap);
    }
    list->items[list->len++] = item;
}

List *get_inodes(char *hex_port) {
    FILE *file = fopen("/proc/net/tcp", "r");

    if (file == NULL) {
        perror("fopen");
        return EXIT_FAILURE;
    }

    List *list = list_create(8);

    char ch;

    int row = 0;

    while (ch != EOF) {

        char buf[512] = {0};
        int count = 0;

        ch = getc(file);

        if (ch == EOF) {
            break;
        }

        while ((ch != '\n') && (ch != EOF)) {
            buf[count++] = ch;
            ch = getc(file);
        }

        if (row == 0) {
            row++;
            continue;
        }

        row++;

        char *token = strtok(buf, " ");

        int column = 0;
        while (column <= 9) {

            if (column == 2) { // dest ports
                char tmp_cmp[5];
                for (int i = 9; i < 13; i++) {
                    tmp_cmp[i - 9] = token[i];
                }
                tmp_cmp[5] = '\0';

                if (strcmp(tmp_cmp, hex_port) == 0) {

                } else {
                    break;
                }
            }

            if (column == 9) { // inodes
                list_add(list, atoi(token));
                break;
            }

            token = strtok(NULL, " ");
            column++;
        }
    }

    return list;
}

// Lo siento, Alberto del futuro
int main(int argc, char **argv) {
    if (argc != 2) {
        printf("Wrong usage >:(\n");
        exit(EXIT_FAILURE);
    }

    // parse port from user
    char hex_port[5];
    sprintf(hex_port, "%04X", atoi(argv[1]));

    List *inodes = get_inodes(hex_port);

    DIR *dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir");
        exit(EXIT_FAILURE);
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        int is_num = 1;
        int idx = 0;
        while (1) {
            if (entry->d_name[idx] == '\0') {
                break;
            } else if (!isdigit(entry->d_name[idx])) { // skip on the non-number dirs
                is_num = 0;
                break;
            }
            idx++;
        }

        if (is_num) {
            char path[256];

            snprintf(path, sizeof(path), "/proc/%s/fd", entry->d_name);
            DIR *subdir = opendir(path);

            if (subdir == NULL) {
                continue;
            }

            struct dirent *subentry;
            while ((subentry = readdir(subdir)) != NULL) {
                snprintf(path, sizeof(path), "/proc/%s/fd/%s", entry->d_name, subentry->d_name);

                char buffer[256];
                char tmp_buffer[256];
                char inode[16];

                ssize_t len = readlink(path, buffer, sizeof(buffer) - 1);

                if (len != -1) {
                    buffer[len] = '\0';
                }

                for (int i = 0; i < 6; i++) {
                    tmp_buffer[i] = buffer[i];
                }
                tmp_buffer[6] = '\0';

                char ch;
                if (strcmp(tmp_buffer, "socket") == 0) {
                    int start = 8;
                    ch = buffer[start];
                    int i = 0;
                    while (buffer[start] != ']' && buffer[start] != '\0' && i < sizeof(inode) - 1) {
                        inode[i++] = buffer[start++];
                    }

                    inode[i] = '\0';

                    for (int i = 0; i < inodes->len; i++) {
                        char inode_str[256];
                        snprintf(inode_str, sizeof(inode_str), "%d", inodes->items[i]);

                        if (strcmp(inode, inode_str) == 0) {
                            char f_path[512];
                            snprintf(f_path, sizeof(f_path), "/proc/%s/comm", entry->d_name);

                            char p_name[256];

                            FILE *comm = fopen(f_path, "r");
                            char chr = getc(comm);
                            int i = 0;
                            while(chr != EOF) {
                                p_name[i++] = chr;
                                chr = getc(comm);
                            }

                            fclose(comm);

                            p_name[i] = '\0';
                            printf("%s", p_name);
                        }
                    }
                }
            }

            closedir(subdir);
        }
    }

    free(inodes);
    return EXIT_SUCCESS;
}
