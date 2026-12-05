#include <errno.h>
#include <ctype.h>
#include <dirent.h>
#include <stddef.h>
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

List *list_create(size_t init_cap);
int list_add(List *list, int item);
void list_destroy(List *list);
long parse_tcp_entry(char *line, const char *hex_port);
List *get_inodes(const char *hex_port);
int str_is_num(const char *str);

// Lo siento, Alberto del futuro
int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Wrong usage >:(\n");
        exit(EXIT_FAILURE);
    }

    char *endptr;
    long port = strtol(argv[1], &endptr, 10);

    if (endptr == argv[1] || *endptr != '\0' || port < 1 || port > 65535) {
        printf("Invalid port\n");
        exit(EXIT_FAILURE);
    }

    // parse port from user
    char hex_port[5];
    snprintf(hex_port, sizeof(hex_port), "%04lX", port);

    // any non-numerical character will be treated as 0000
    if (strcmp(hex_port, "0000") == 0) {
        printf("Invalid port\n");
        exit(EXIT_FAILURE);
    }

    printf("hex_port: %s\n", hex_port);

    List *inodes = get_inodes(hex_port);

    DIR *dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir");
        exit(EXIT_FAILURE);
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {

        // parse number directories
        if (str_is_num(entry->d_name)) {
            char path[1024];

            snprintf(path, sizeof(path), "/proc/%s/fd", entry->d_name);

            DIR *subdir = opendir(path);
            if (subdir == NULL) {
                continue;
            }

            struct dirent *subentry;
            while ((subentry = readdir(subdir)) != NULL) {
                snprintf(path, sizeof(path), "/proc/%s/fd/%s", entry->d_name, subentry->d_name);

                char link_str[256];
                char inode[16];

                ssize_t len = readlink(path, link_str, sizeof(link_str) - 1);

                if (len == -1) {
                    continue;
                }

                link_str[len] = '\0';

                // link_str looks like : "socket:[12345]"
                if (strncmp(link_str, "socket", 6) == 0) {
                    size_t start = strcspn(link_str, "[") + 1;
                    size_t end = strcspn(link_str, "]");
                    size_t len = end - start;

                    if (end > start && end - start < sizeof(inode)) {
                        memcpy(inode, link_str + start, len);
                        inode[len] = '\0';
                    } else {
                        continue;
                    }

                    // check for matching inodes
                    for (int i = 0; i < inodes->len; i++) {
                        char inode_str[256];
                        snprintf(inode_str, sizeof(inode_str), "%d", inodes->items[i]);

                        if (strcmp(inode, inode_str) == 0) {
                            char f_path[512];
                            snprintf(f_path, sizeof(f_path), "/proc/%s/comm", entry->d_name);

                            FILE *comm = fopen(f_path, "r");
                            if (comm == NULL) {
                                perror("fopen");
                                continue;
                            }

                            char p_name[256];
                            fgets(p_name, sizeof(p_name), comm);

                            fclose(comm);

                            printf("%s", p_name);
                        }
                    }
                }
            }
            closedir(subdir);
        }
    }
    closedir(dir);

    list_destroy(inodes);
    return EXIT_SUCCESS;
}

List *list_create(size_t init_cap) {
    List *list = malloc(sizeof(List));
    if (list == NULL) {
        perror("malloc");
        return NULL;
    }

    list->items = malloc(sizeof(int) * init_cap);
    if (list->items == NULL) {
        perror("malloc");
        free(list);
        return NULL;
    }

    list->len = 0;
    list->cap = init_cap;

    return list;
}

int list_add(List *list, const int item) {
    if (list->len == list->cap) {
        size_t new_cap = list->cap * 2;
        int *tmp = realloc(list->items, sizeof(list->items[0]) * new_cap);
        if (tmp == NULL) {
            perror("realloc");
            return 0;
        }

        list->items = tmp;
        list->cap *= 2;
    }
    list->items[list->len++] = item;
    return 1;
}

void list_destroy(List *list) {
    if (list == NULL) {
        return;
    }

    free(list->items);
    free(list);
}

long parse_tcp_entry(char *line, const char *hex_port) {
    char *token = strtok(line, " \t\n");
    int col = 0;

    while (token != NULL && col <= 9) {

        if (col == 2) { // destination address col
            char current_port[5];

            // Extract the last 4 characters (port)
            strcpy(current_port, token + strlen(token) - 4);

            if (strcmp(current_port, hex_port) != 0) {
                return -1; // Invalid row
            }
        }

        if (col == 9) { // inodes col
            char *endptr;
            errno = 0;

            long inode = strtol(token, &endptr, 10);
            if (errno == ERANGE || endptr == token || *endptr != '\0') {
                return -1;
            }

            return inode;
        }

        token = strtok(NULL, " \t\n");
        col++;
    }

    return -1;
}

List *get_inodes(const char *hex_port) {
    FILE *tcp_file = fopen("/proc/net/tcp", "r");
    if (tcp_file == NULL) {
        perror("fopen");
        return NULL;
    }

    List *inode_list = list_create(8);
    if (inode_list == NULL) {
        fclose(tcp_file);
        return NULL;
    }

    char line[256];
    int row = 0;

    // Read every line of /proc/net/tcp
    while (fgets(line, sizeof(line), tcp_file) != NULL) {
        if (row++ == 0) { // Skip headers
            continue;
        }

        long inode = parse_tcp_entry(line, hex_port);

        if (inode != -1) {
            list_add(inode_list, inode);
        }
    }

    fclose(tcp_file);
    return inode_list;
}

int str_is_num(const char *str) {
    if (str == NULL || *str == '\0')
        return 0;

    while (*str) {
        if (!isdigit((unsigned char)*str))
            return 0;

        str++;
    }

    return 1;
}