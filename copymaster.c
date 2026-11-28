#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "options.h"
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#include <stdbool.h>
#include <dirent.h>
#include <time.h>
#include <inttypes.h>

void FatalError(char c, const char *msg, int exit_status);
void PrintCopymasterOptions(struct CopymasterOptions *cpm_options);

bool failedToOpen(int des, int des2);
int getInfileSize(struct CopymasterOptions cpm_options);
bool fileExists(int fileSize);
int getOutfileSize(struct CopymasterOptions cpm_options);

bool controlCopyRegular(struct CopymasterOptions cpm_options);

int main(int argc, char *argv[])
{
    struct CopymasterOptions cpm_options = ParseCopymasterOptions(argc, argv);

    //-------------------------------------------------------------------
    // Kontrola hodnot prepinacov
    //-------------------------------------------------------------------

    // Vypis hodnot prepinacov odstrante z finalnej verzie

    PrintCopymasterOptions(&cpm_options);

    //-------------------------------------------------------------------
    // Osetrenie prepinacov pred kopirovanim
    //-------------------------------------------------------------------

    if (cpm_options.fast && cpm_options.slow)
    {
        fprintf(stderr, "CHYBA PREPINACOV\n");
        exit(EXIT_FAILURE);
    }

    if (controlCopyRegular(cpm_options))
    {
        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('B', "INA CHYBA", 21);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('B', "INA CHYBA", 21);
        }

        char buff[4096];
        ssize_t n;

        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('B', "INA CHYBA", 21);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('B', "INA CHYBA", 21);
        }

        close(des);
        close(des2);

        return 0;
    }

    if (cpm_options.fast)
    {
        int des = open(cpm_options.infile, O_RDONLY),
            des2 = open(cpm_options.outfile, O_WRONLY);

        if (failedToOpen(des, des2))
        {
            FatalError('f', "INA CHYBA", -1);
        }

        int size = getInfileSize(cpm_options);
        char buff[size];

        if (read(des, &buff, size) == -1 || write(des2, &buff, size) == -1)
        {
            FatalError('f', "INA CHYBA", -1);
        }

        close(des);
        close(des2);
    }
    else if (cpm_options.slow)
    {
        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('s', "INA CHYBA", -1);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('s', "INA CHYBA", -1);
        }

        char buff;
        ssize_t n;

        while ((n = read(des, &buff, 1)) > 0)
        {
            if (write(des2, &buff, 1) == -1)
            {
                close(des);
                close(des2);
                FatalError('s', "INA CHYBA", -1);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('s', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        return 0;
    }
    else if (cpm_options.create)
    {
        if (cpm_options.delete_opt)
        {
            if (access(cpm_options.outfile, F_OK) != -1)
            {
                if (unlink(cpm_options.outfile) == -1)
                {
                    FatalError('d', "INA CHYBA", -1);
                }
            }
        }

        mode_t create_mode = cpm_options.create_mode;

        if (create_mode < 0 || create_mode > 0777)
        {
            FatalError('c', "ZLE PRAVA", 23);
        }

        if (access(cpm_options.outfile, F_OK) != -1)
        {
            FatalError('c', "SUBOR EXISTUJE", 23);
        }

        mode_t original_umask = umask(0);
        mode_t umask_mode = 0;

        for (int i = 0; i < kUMASK_OPTIONS_MAX_SZ && cpm_options.umask_options[i][0] != '\0'; i++)
        {
            char type = cpm_options.umask_options[i][0];
            char op = cpm_options.umask_options[i][1];
            char perm = cpm_options.umask_options[i][2];

            mode_t mask = 0;
            switch (perm)
            {
            case 'r':
                mask = S_IRUSR | S_IRGRP | S_IROTH;
                break;
            case 'w':
                mask = S_IWUSR | S_IWGRP | S_IWOTH;
                break;
            case 'x':
                mask = S_IXUSR | S_IXGRP | S_IXOTH;
                break;
            default:
                FatalError('u', "ZLA MASKA", 32);
            }

            if (type == 'u')
                mask &= S_IRWXU;
            else if (type == 'g')
                mask &= S_IRWXG;
            else if (type == 'o')
                mask &= S_IRWXO;
            else
                FatalError('u', "ZLA MASKA", 32);

            if (op == '+')
                umask_mode &= ~mask;
            else if (op == '-')
                umask_mode |= mask;
            else
                FatalError('u', "ZLA MASKA", 32);
        }

        umask(umask_mode);

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_EXCL, create_mode);
        umask(original_umask);

        if (des2 == -1)
        {
            FatalError('c', "INA CHYBA", -1);
        }

        struct stat st;
        if (stat(cpm_options.outfile, &st) == 0 && (st.st_mode & 0777) != create_mode)
        {
            if (chmod(cpm_options.outfile, create_mode) == -1)
            {
                close(des2);
                FatalError('c', "INA CHYBA", -1);
            }
        }

        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            close(des2);
            FatalError('c', "INA CHYBA", -1);
        }

        char buff[4096];
        ssize_t n;
        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('c', "INA CHYBA", -1);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('c', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        return 0;
    }
    else if (cpm_options.overwrite)
    {

        int des = open(cpm_options.infile, O_RDONLY),
            des2 = open(cpm_options.outfile, O_TRUNC | O_WRONLY);

        if (errno == 2)
        {
            FatalError('o', "SUBOR NEEXISTUJE", 24);
        }
        if (failedToOpen(des, des2))
        {
            FatalError('o', "INA CHYBA", 24);
        }

        int size = getInfileSize(cpm_options);
        char buff[size];

        if (read(des, &buff, size) == -1 || write(des2, &buff, size) == -1)
        {
            FatalError('o', "INA CHYBA", 24);
        }

        close(des);
        close(des2);
    }

    else if (cpm_options.append)
    {
        if (!fileExists(getOutfileSize(cpm_options)))
        {
            FatalError('a', "SUBOR NEEXISTUJE", 22);
        }

        int des = open(cpm_options.infile, O_RDONLY),
            des2 = open(cpm_options.outfile, O_WRONLY | O_APPEND, 0644);

        if (failedToOpen(des, des2))
        {
            FatalError('a', "INA CHYBA", 22);
        }

        int size = getInfileSize(cpm_options);
        char buff[size];

        if (read(des, &buff, size) == -1 || write(des2, &buff, size) == -1)
        {
            FatalError('a', "INA CHYBA", 22);
        }
        close(des);
        close(des2);
    }

    else if (cpm_options.lseek)
    {
        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('l', "INA CHYBA", -1);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('l', "INA CHYBA", -1);
        }

        if (lseek(des, cpm_options.lseek_options.pos1, SEEK_SET) == -1)
        {
            close(des);
            close(des2);
            FatalError('l', "CHYBA POZICIE infile", 33);
        }

        int seek_mode;
        switch (cpm_options.lseek_options.x)
        {
        case 'b':
            seek_mode = SEEK_SET;
            break;
        case 'e':
            seek_mode = SEEK_END;
            break;
        case 'c':
            seek_mode = SEEK_CUR;
            break;
        default:
            close(des);
            close(des2);
            FatalError('l', "CHYBA POZICIE outfile", 33);
        }

        if (lseek(des2, cpm_options.lseek_options.pos2, seek_mode) == -1)
        {
            close(des);
            close(des2);
            FatalError('l', "CHYBA POZICIE outfile", 33);
        }

        char buff[4096];
        ssize_t bytes_to_copy = cpm_options.lseek_options.num;
        ssize_t bytes_read, bytes_written;

        while (bytes_to_copy > 0 && (bytes_read = read(des, buff, bytes_to_copy < sizeof(buff) ? bytes_to_copy : sizeof(buff))) > 0)
        {
            bytes_written = write(des2, buff, bytes_read);
            if (bytes_written != bytes_read)
            {
                close(des);
                close(des2);
                FatalError('l', "INA CHYBA", -1);
            }
            bytes_to_copy -= bytes_read;
        }

        if (bytes_read == -1)
        {
            close(des);
            close(des2);
            FatalError('l', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        return 0;
    }

    else if (cpm_options.delete_opt)
    {
        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('d', "INA CHYBA", 26);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('d', "INA CHYBA", 26);
        }

        char buff[4096];
        ssize_t n;

        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('d', "INA CHYBA", 26);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('d', "INA CHYBA", 26);
        }

        close(des);
        close(des2);

        if (remove(cpm_options.infile) == -1)
        {
            FatalError('d', "SUBOR NEBOL ZMAZANY", 26);
        }

        return 0;
    }

    else if (cpm_options.chmod)
    {
        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('m', "INA CHYBA", -1);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('m', "INA CHYBA", -1);
        }

        char buff[4096];
        ssize_t n;

        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('m', "INA CHYBA", -1);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('m', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        if (chmod(cpm_options.outfile, cpm_options.chmod_mode) == -1)
        {
            FatalError('m', "INA CHYBA", -1);
        }

        return 0;
    }
    else if (cpm_options.inode)
    {
        struct stat st;
        if (stat(cpm_options.infile, &st) == -1)
        {
            FatalError('i', "INA CHYBA", -1);
        }

        if (st.st_ino != cpm_options.inode_number)
        {
            FatalError('i', "ZLY INODE", 27);
        }

        if (!S_ISREG(st.st_mode))
        {
            FatalError('i', "ZLY TYP VSTUPNEHO SUBORU", 27);
        }

        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('i', "INA CHYBA", -1);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (des2 == -1)
        {
            close(des);
            FatalError('i', "INA CHYBA", -1);
        }

        char buff[4096];
        ssize_t n;

        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('i', "INA CHYBA", -1);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('i', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        return 0;
    }

    if (cpm_options.truncate)
    {
        int des = open(cpm_options.infile, O_RDONLY),
            des2 = open(cpm_options.outfile, O_WRONLY);

        if (failedToOpen(des, des2))
            FatalError('t', "INA CHYBA", 31);

        int size = getInfileSize(cpm_options);
        char buff[size];

        if (read(des, &buff, size) == -1 || write(des2, &buff, size) == -1)
            FatalError('t', "INA CHYBA", 31);

        close(des);
        close(des2);

        struct stat st;

        stat(cpm_options.infile, &st);

        if (!S_ISREG(st.st_mode))
            FatalError('t', "VSTUPNY SUBOR NEZMENENY", 31);

        truncate(cpm_options.infile, cpm_options.truncate_size);
    }
    else if (cpm_options.link)
    {
        int des = open(cpm_options.infile, O_RDONLY);

        if (errno == 2)
        {
            FatalError('K', "VSTUPNY SUBOR NEEXISTUJE", 30);
        }

        close(des);

        if (link(cpm_options.infile, cpm_options.outfile) == 0)
        {
            return 0;
        }
        else
        {

            FatalError('K', "VYSTUPNY SUBOR NEVYTVORENY", 30);
        }
    }

    else if (cpm_options.umask)
    {
        mode_t rights = umask(0777);
        umask(rights);
    }

    else if (cpm_options.directory)
    {
        DIR *dir = opendir(cpm_options.infile);
        if (dir == NULL)
        {
            FatalError('D', "VSTUPNY SUBOR NIE JE ADRESAR", 28);
        }

        FILE *outfile = fopen(cpm_options.outfile, "w");
        if (outfile == NULL)
        {
            closedir(dir);
            FatalError('D', "VYSTUPNY SUBOR - CHYBA", 28);
        }

        struct dirent *entry;
        struct stat st;
        char filepath[PATH_MAX];
        char date[20];
        struct tm *tm_info;

        while ((entry = readdir(dir)) != NULL)
        {
            snprintf(filepath, sizeof(filepath), "%s/%s", cpm_options.infile, entry->d_name);
            if (stat(filepath, &st) == -1)
            {
                fclose(outfile);
                closedir(dir);
                FatalError('D', "INA CHYBA", 28);
            }

            tm_info = localtime(&st.st_mtime);
            strftime(date, sizeof(date), "%d-%m-%Y", tm_info);

            fprintf(outfile, "%c%s%s%s%s%s%s%s%s%s %lu %u %u %ld %s %s\n",
                    S_ISDIR(st.st_mode) ? 'd' : '-',
                    (st.st_mode & S_IRUSR) ? "r" : "-",
                    (st.st_mode & S_IWUSR) ? "w" : "-",
                    (st.st_mode & S_IXUSR) ? "x" : "-",
                    (st.st_mode & S_IRGRP) ? "r" : "-",
                    (st.st_mode & S_IWGRP) ? "w" : "-",
                    (st.st_mode & S_IXGRP) ? "x" : "-",
                    (st.st_mode & S_IROTH) ? "r" : "-",
                    (st.st_mode & S_IWOTH) ? "w" : "-",
                    (st.st_mode & S_IXOTH) ? "x" : "-",
                    st.st_nlink,
                    st.st_uid,
                    st.st_gid,
                    st.st_size,
                    date,
                    entry->d_name);
        }

        fclose(outfile);
        closedir(dir);

        return 0;
    }
    else if (cpm_options.sparse)
    {
        struct stat st;          // Structure to hold file status information.
        int input_fd, output_fd; // File descriptors for input and output files.
        char *buffer;            // Buffer for reading data from the input file.
        ssize_t bytes_read;      // Number of bytes read from the input file.

        input_fd = open(cpm_options.infile, O_RDONLY);
        if (input_fd < 0)
        {
            FatalError('S', "INA CHYBA", -1);
        }

        if (fstat(input_fd, &st) < 0)
        {
            close(input_fd);
            FatalError('S', "INA CHYBA", -1);
        }

        buffer = (char *)malloc(st.st_blksize);
        if (buffer == NULL)
        {
            close(input_fd);
            FatalError('S', "INA CHYBA", -1);
        }

        output_fd = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (output_fd < 0)
        {
            free(buffer);
            close(input_fd);
            FatalError('S', "INA CHYBA", -1);
        }

        while ((bytes_read = read(input_fd, buffer, st.st_blksize)) > 0)
        {
            ssize_t i;
            ssize_t start = 0;
            for (i = 0; i < bytes_read; i++)
            {
                if (buffer[i] != 0)
                {
                    if (start < i)
                    {
                        if (lseek(output_fd, i - start, SEEK_CUR) == -1)
                        {
                            free(buffer);
                            close(input_fd);
                            close(output_fd);
                            FatalError('S', "INA CHYBA", -1);
                        }
                    }
                    if (write(output_fd, &buffer[i], 1) != 1)
                    {
                        free(buffer);
                        close(input_fd);
                        close(output_fd);
                        FatalError('S', "INA CHYBA", -1);
                    }
                    start = i + 1;
                }
            }
        }

        if (bytes_read < 0)
        {
            free(buffer);
            close(input_fd);
            close(output_fd);
            FatalError('S', "INA CHYBA", -1);
        }

        close(input_fd);
        close(output_fd);

        struct stat out_stat;
        if (stat(cpm_options.outfile, &out_stat) < 0)
        {
            free(buffer);
            FatalError('S', "INA CHYBA", -1);
        }

        if (out_stat.st_size == out_stat.st_blocks * st.st_blksize)
        {
            free(buffer);
            FatalError('S', "RIEDKY SUBOR NEVYTVORENY", 41);
        }

        free(buffer);
        return 0;
    }

    else if (cpm_options.delete_opt && cpm_options.create)
    {
        mode_t create_mode = cpm_options.create_mode;

        if (create_mode < 0 || create_mode > 0777)
        {
            FatalError('c', "ZLE PRAVA", 23);
        }

        if (access(cpm_options.outfile, F_OK) != -1)
        {
            FatalError('c', "SUBOR EXISTUJE", 23);
        }

        mode_t umask_mode = 0;
        for (int i = 0; i < kUMASK_OPTIONS_MAX_SZ && cpm_options.umask_options[i][0] != '\0'; i++)
        {
            char type = cpm_options.umask_options[i][0];
            char op = cpm_options.umask_options[i][1];
            char perm = cpm_options.umask_options[i][2];

            mode_t mask = 0;
            switch (perm)
            {
            case 'r':
                mask = S_IRUSR | S_IRGRP | S_IROTH;
                break;
            case 'w':
                mask = S_IWUSR | S_IWGRP | S_IWOTH;
                break;
            case 'x':
                mask = S_IXUSR | S_IXGRP | S_IXOTH;
                break;
            default:
                FatalError('u', "ZLA MASKA", 32);
            }

            switch (type)
            {
            case 'u':
                mask &= S_IRWXU;
                break;
            case 'g':
                mask &= S_IRWXG;
                break;
            case 'o':
                mask &= S_IRWXO;
                break;
            default:
                FatalError('u', "ZLA MASKA", 32);
            }

            if (op == '+')
            {
                umask_mode &= ~mask;
            }
            else if (op == '-')
            {
                umask_mode |= mask;
            }
            else
            {
                FatalError('u', "ZLA MASKA", 32);
            }
        }

        umask(umask_mode);

        int des = open(cpm_options.infile, O_RDONLY);
        if (des == -1)
        {
            FatalError('c', "INA CHYBA", -1);
        }

        int des2 = open(cpm_options.outfile, O_WRONLY | O_CREAT | O_EXCL, create_mode);
        if (des2 == -1)
        {
            close(des);
            FatalError('c', "INA CHYBA", -1);
        }

        char buff[4096];
        ssize_t n;

        while ((n = read(des, buff, sizeof(buff))) > 0)
        {
            if (write(des2, buff, n) == -1)
            {
                close(des);
                close(des2);
                FatalError('c', "INA CHYBA", -1);
            }
        }

        if (n == -1)
        {
            close(des);
            close(des2);
            FatalError('c', "INA CHYBA", -1);
        }

        close(des);
        close(des2);

        if (remove(cpm_options.infile) == -1)
        {
            FatalError('d', "SUBOR NEBOL ZMAZANY", 26);
        }

        return 0;
    }

    return 0;
}

void FatalError(char c, const char *msg, int exit_status)
{
    fprintf(stderr, "%c:%d:%s:%s\n", c, errno, strerror(errno), msg);
    exit(exit_status);
}

void PrintCopymasterOptions(struct CopymasterOptions *cpm_options)
{
    if (cpm_options == 0)
        return;

    printf("infile:        %s\n", cpm_options->infile);
    printf("outfile:       %s\n", cpm_options->outfile);

    printf("fast:          %d\n", cpm_options->fast);
    printf("slow:          %d\n", cpm_options->slow);
    printf("create:        %d\n", cpm_options->create);
    printf("create_mode:   %o\n", (unsigned int)cpm_options->create_mode);
    printf("overwrite:     %d\n", cpm_options->overwrite);
    printf("append:        %d\n", cpm_options->append);
    printf("lseek:         %d\n", cpm_options->lseek);

    printf("lseek_options.x:    %d\n", cpm_options->lseek_options.x);
    printf("lseek_options.pos1: %ld\n", cpm_options->lseek_options.pos1);
    printf("lseek_options.pos2: %ld\n", cpm_options->lseek_options.pos2);
    printf("lseek_options.num:  %lu\n", cpm_options->lseek_options.num);

    printf("directory:     %d\n", cpm_options->directory);
    printf("delete_opt:    %d\n", cpm_options->delete_opt);
    printf("chmod:         %d\n", cpm_options->chmod);
    printf("chmod_mode:    %o\n", (unsigned int)cpm_options->chmod_mode);
    printf("inode:         %d\n", cpm_options->inode);
    printf("inode_number:  %lu\n", cpm_options->inode_number);

    printf("umask:\t%d\n", cpm_options->umask);
    for (unsigned int i = 0; i < kUMASK_OPTIONS_MAX_SZ; ++i)
    {
        if (cpm_options->umask_options[i][0] == 0)
        {
            break;
        }
        printf("umask_options[%u]: %s\n", i, cpm_options->umask_options[i]);
    }

    printf("link:          %d\n", cpm_options->link);
    printf("truncate:      %d\n", cpm_options->truncate);
    printf("truncate_size: %ld\n", cpm_options->truncate_size);
    printf("sparse:        %d\n", cpm_options->sparse);
}

bool failedToOpen(int des, int des2)
{

    return des == -1 || des2 == -2;
}

int getInfileSize(struct CopymasterOptions cpm_options)
{
    struct stat st;
    stat(cpm_options.infile, &st);
    int size = st.st_size;
    return size;
}

int getOutfileSize(struct CopymasterOptions cpm_options)
{
    struct stat st;
    stat(cpm_options.outfile, &st);
    int size = st.st_size;
    return size;
}

bool fileExists(int fileSize)
{
    return fileSize > 0;
}

bool controlCopyRegular(struct CopymasterOptions cpm_options)
{

    return !cpm_options.fast && !cpm_options.slow && !cpm_options.create &&
           !cpm_options.overwrite && !cpm_options.append && !cpm_options.lseek &&
           !cpm_options.directory && !cpm_options.delete_opt && !cpm_options.chmod &&
           !cpm_options.inode && !cpm_options.umask && !cpm_options.link &&
           !cpm_options.truncate && !cpm_options.sparse;
}
