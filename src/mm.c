#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mm.h"
#include <sys/mman.h>
#include <sys/stat.h>
#include <omp.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>

static double parse_double_bounded(const char *start, const char *end, const char **next_ptr)
{
    const char *p = start;
    while (p < end && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
    {
        p++;
    }
    size_t len = (size_t)(p - start);
    char buf[128];
    if (len >= sizeof(buf))
    {
        len = sizeof(buf) - 1;
    }
    memcpy(buf, start, len);
    buf[len] = '\0';

    char *endptr = NULL;
    double val = strtod(buf, &endptr);
    if (next_ptr)
    {
        *next_ptr = start + (size_t)(endptr - buf);
    }
    return val;
}

int initialize_mm_omp(const char *file, struct mmdata *mm)
{
    if (!file || !mm)
    {
        return -1;
    }

    int fd = open(file, O_RDONLY);
    if (fd == -1)
    {
        perror("Failed to open file");
        return -1;
    }

    struct stat sb;
    if (fstat(fd, &sb) == -1)
    {
        perror("Failed to get file size");
        close(fd);
        return -1;
    }

    if (sb.st_size <= 0)
    {
        close(fd);
        return -1;
    }

    const char *file_data = (const char *)mmap(NULL, (size_t)sb.st_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (file_data == MAP_FAILED)
    {
        perror("mmap failed");
        close(fd);
        return -1;
    }

    const char *p = file_data;
    const char *file_end = file_data + sb.st_size;

    memset(mm, 0, sizeof(*mm));

    char first_line[MM_MAXLINE];
    int iter = 0;
    while (p < file_end && *p != '\n' && iter < MM_MAXLINE - 1)
    {
        first_line[iter++] = *p++;
    }
    first_line[iter] = '\0';
    if (p < file_end && *p == '\n') p++;

    if (first_line[0] == '%')
    {
        if (strstr(first_line, "symmetric") != NULL)
        {
            mm->symmetricity = 1;
        }
        while (p < file_end && *p == '%')
        {
            const char *nl = (const char *)memchr(p, '\n', (size_t)(file_end - p));
            p = nl ? nl + 1 : file_end;
        }
    }

    while (p < file_end && (*p == ' ' || *p == '\t')) p++;
    mm->N = 0;
    while (p < file_end && *p >= '0' && *p <= '9') { mm->N = mm->N * 10 + (*p - '0'); p++; }

    while (p < file_end && (*p == ' ' || *p == '\t')) p++;
    mm->M = 0;
    while (p < file_end && *p >= '0' && *p <= '9') { mm->M = mm->M * 10 + (*p - '0'); p++; }

    while (p < file_end && (*p == ' ' || *p == '\t')) p++;
    mm->NNZ = 0;
    while (p < file_end && *p >= '0' && *p <= '9') { mm->NNZ = mm->NNZ * 10 + (*p - '0'); p++; }

    const char *nl = (const char *)memchr(p, '\n', (size_t)(file_end - p));
    p = nl ? nl + 1 : file_end;

    if (mm->NNZ <= 0)
    {
        mm->binary = 1;
        mm->realnnz = 0;
        munmap((void *)file_data, (size_t)sb.st_size);
        close(fd);
        return 0;
    }

    mm->x = (int *)malloc((size_t)mm->NNZ * sizeof(int));
    mm->y = (int *)malloc((size_t)mm->NNZ * sizeof(int));
    mm->v = NULL;
    if (!mm->x || !mm->y)
    {
        freemm(mm);
        munmap((void *)file_data, (size_t)sb.st_size);
        close(fd);
        return -1;
    }

    const char *data_start = p;

    const char *peek = data_start;
    while (peek < file_end && (*peek == ' ' || *peek == '\t')) peek++;
    while (peek < file_end && *peek >= '0' && *peek <= '9') peek++;
    while (peek < file_end && (*peek == ' ' || *peek == '\t')) peek++;
    while (peek < file_end && *peek >= '0' && *peek <= '9') peek++;
    while (peek < file_end && (*peek == ' ' || *peek == '\t')) peek++;

    if (peek < file_end && *peek != '\n' && *peek != '\r')
    {
        mm->binary = 0;
        mm->v = (double *)malloc((size_t)mm->NNZ * sizeof(double));
        if (!mm->v)
        {
            freemm(mm);
            munmap((void *)file_data, (size_t)sb.st_size);
            close(fd);
            return -1;
        }
    }
    else
    {
        mm->binary = 1;
    }

    int num_threads = omp_get_max_threads();
    long *thread_offsets = (long *)calloc((size_t)num_threads, sizeof(long));
    long *thread_counts = (long *)calloc((size_t)num_threads, sizeof(long));
    if (!thread_offsets || !thread_counts)
    {
        free(thread_offsets);
        free(thread_counts);
        freemm(mm);
        munmap((void *)file_data, (size_t)sb.st_size);
        close(fd);
        return -1;
    }

    int global_diag = 0;
    size_t data_len = (size_t)(file_end - data_start);

    int * restrict local_x = mm->x;
    int * restrict local_y = mm->y;
    double * restrict local_v = mm->v;
    int is_binary = mm->binary;
    int is_symmetric = mm->symmetricity;
    long max_nnz = mm->NNZ;

    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        size_t chunk_size = data_len / (size_t)num_threads;

        const char *my_start = data_start + (size_t)tid * chunk_size;
        const char *my_end = (tid == num_threads - 1) ? file_end : my_start + chunk_size;

        if (tid > 0)
        {
            const char *next_nl = (const char *)memchr(my_start, '\n', (size_t)(file_end - my_start));
            my_start = next_nl ? next_nl + 1 : file_end;
        }
        if (tid < num_threads - 1)
        {
            const char *next_nl = (const char *)memchr(my_end, '\n', (size_t)(file_end - my_end));
            my_end = next_nl ? next_nl + 1 : file_end;
        }

        // --- Phase 1: Line counting ---
        long my_nnz = 0;
        const char *ptr = my_start;
        while (ptr < my_end)
        {
            while (ptr < my_end && (*ptr == ' ' || *ptr == '\t')) ptr++;
            if (ptr < my_end && ((*ptr >= '0' && *ptr <= '9') || *ptr == '-'))
            {
                my_nnz++;
            }
            const char *line_end = (const char *)memchr(ptr, '\n', (size_t)(my_end - ptr));
            ptr = line_end ? line_end + 1 : my_end;
        }
        thread_counts[tid] = my_nnz;

        #pragma omp barrier

        #pragma omp single
        {
            long current_offset = 0;
            for (int i = 0; i < num_threads; i++)
            {
                thread_offsets[i] = current_offset;
                current_offset += thread_counts[i];
            }
        }

        // --- Phase 2: Parallel Write to Memory ---
        long idx = thread_offsets[tid];
        ptr = my_start;
        int local_diag = 0;

        while (ptr < my_end && idx < max_nnz)
        {
            while (ptr < my_end && (*ptr == ' ' || *ptr == '\t')) ptr++;
            if (ptr >= my_end || (!(*ptr >= '0' && *ptr <= '9') && *ptr != '-'))
            {
                const char *line_end = (const char *)memchr(ptr, '\n', (size_t)(my_end - ptr));
                ptr = line_end ? line_end + 1 : my_end;
                continue;
            }

            int r = 0, c = 0;
            double v = 0.0;

            while (ptr < my_end && *ptr >= '0' && *ptr <= '9') { r = r * 10 + (*ptr - '0'); ptr++; }
            while (ptr < my_end && (*ptr == ' ' || *ptr == '\t')) ptr++;
            while (ptr < my_end && *ptr >= '0' && *ptr <= '9') { c = c * 10 + (*ptr - '0'); ptr++; }

            if (!is_binary)
            {
                while (ptr < my_end && (*ptr == ' ' || *ptr == '\t')) ptr++;

                if (ptr < my_end && *ptr != '\n' && *ptr != '\r')
                {
                    const char *val_start = ptr;
                    double sign = 1.0;
                    if (*ptr == '-') { sign = -1.0; ptr++; }
                    else if (*ptr == '+') { ptr++; }

                    while (ptr < my_end && *ptr >= '0' && *ptr <= '9')
                    {
                        v = v * 10.0 + (*ptr - '0');
                        ptr++;
                    }
                    if (ptr < my_end && *ptr == '.')
                    {
                        ptr++;
                        double frac = 1.0;
                        while (ptr < my_end && *ptr >= '0' && *ptr <= '9')
                        {
                            frac *= 0.1;
                            v += (*ptr - '0') * frac;
                            ptr++;
                        }
                    }
                    if (ptr < my_end && (*ptr == 'e' || *ptr == 'E'))
                    {
                        v = parse_double_bounded(val_start, my_end, &ptr);
                    }
                    else
                    {
                        v *= sign;
                    }
                }
            }

            local_x[idx] = r - 1;
            local_y[idx] = c - 1;
            if (!is_binary)
            {
                local_v[idx] = v;
            }

            if (is_symmetric && local_x[idx] == local_y[idx])
            {
                local_diag++;
            }

            idx++;
            const char *line_end = (const char *)memchr(ptr, '\n', (size_t)(my_end - ptr));
            ptr = line_end ? line_end + 1 : my_end;
        }

        #pragma omp atomic
        global_diag += local_diag;
    }

    mm->ndiagonal = global_diag;
    mm->realnnz = (!mm->symmetricity) ? mm->NNZ : 2 * mm->NNZ - mm->ndiagonal;
    madvise((void *)file_data, (size_t)sb.st_size, MADV_DONTNEED);
    free(thread_offsets);
    free(thread_counts);
    munmap((void *)file_data, (size_t)sb.st_size);
    close(fd);
    return 0;
}

int initialize_mm(const char *file, struct mmdata *mm)
{
    if (!file || !mm)
    {
        return -1;
    }

    char line[MM_MAXLINE];
    char *saveptr = NULL;
    char *token = NULL;

    FILE *f = fopen(file, "r");
    if (f == NULL)
    {
        perror("Failed to open file");
        return -1;
    }

    memset(mm, 0, sizeof(*mm));

    if (!fgets(line, MM_MAXLINE, f))
    {
        fclose(f);
        return -1;
    }

    if (line[0] == '%')
    {
        token = strtok_r(line, " \t\r\n", &saveptr);
        while (token != NULL)
        {
            if (!strcmp(token, "symmetric"))
            {
                mm->symmetricity = 1;
                break;
            }
            token = strtok_r(NULL, " \t\r\n", &saveptr);
        }

        do
        {
            if (!fgets(line, MM_MAXLINE, f))
            {
                fclose(f);
                return -1;
            }
        } while (line[0] == '%');
    }

    if (sscanf(line, " %ld %ld %ld", &mm->N, &mm->M, &mm->NNZ) != 3)
    {
        fclose(f);
        return -1;
    }

    if (mm->NNZ <= 0)
    {
        mm->binary = 1;
        mm->realnnz = 0;
        fclose(f);
        return 0;
    }

    mm->x = (int *)malloc((size_t)mm->NNZ * sizeof(int));
    mm->y = (int *)malloc((size_t)mm->NNZ * sizeof(int));
    mm->v = NULL;
    if (!mm->x || !mm->y)
    {
        freemm(mm);
        fclose(f);
        return -1;
    }

    if (!fgets(line, MM_MAXLINE, f))
    {
        freemm(mm);
        fclose(f);
        return -1;
    }

    double v = 0.0;
    int scanned = sscanf(line, " %d %d %lf", &mm->x[0], &mm->y[0], &v);
    if (scanned == 2)
    {
        mm->binary = 1;
    }
    else if (scanned == 3)
    {
        mm->binary = 0;
        mm->v = (double *)malloc((size_t)mm->NNZ * sizeof(double));
        if (!mm->v)
        {
            freemm(mm);
            fclose(f);
            return -1;
        }
        mm->v[0] = v;
    }
    else
    {
        freemm(mm);
        fclose(f);
        return -1;
    }

    mm->x[0]--;
    mm->y[0]--;
    if (mm->symmetricity && mm->x[0] == mm->y[0])
    {
        mm->ndiagonal++;
    }

    for (long int i = 1; i < mm->NNZ; i++)
    {
        if (!fgets(line, MM_MAXLINE, f))
        {
            freemm(mm);
            fclose(f);
            return -1;
        }
        if (!mm->binary)
        {
            if (sscanf(line, " %d %d %lf", &mm->x[i], &mm->y[i], &mm->v[i]) != 3)
            {
                freemm(mm);
                fclose(f);
                return -1;
            }
        }
        else
        {
            if (sscanf(line, " %d %d", &mm->x[i], &mm->y[i]) != 2)
            {
                freemm(mm);
                fclose(f);
                return -1;
            }
        }

        mm->x[i]--;
        mm->y[i]--;

        if (mm->symmetricity && mm->x[i] == mm->y[i])
        {
            mm->ndiagonal++;
        }
    }

    mm->realnnz = (!mm->symmetricity) ? mm->NNZ : 2 * mm->NNZ - mm->ndiagonal;
    fclose(f);
    return 0;
}

void convert_to_csr(struct mmdata *mm, struct csrdata *csr)
{
    long int N = mm->N;
    int *row_counts = (int *)calloc((size_t)(N + 1), sizeof(int));
    long int total_nnz = mm->realnnz;

    csr->xadj = (int *)malloc((size_t)(N + 1) * sizeof(int));
    csr->adj = (total_nnz > 0) ? (int *)malloc((size_t)total_nnz * sizeof(int)) : NULL;
    csr->values = (mm->binary || total_nnz <= 0) ? NULL : (double *)malloc((size_t)total_nnz * sizeof(double));
    csr->xadj_size = mm->N;

    for (long int i = 0; i < mm->NNZ; i++)
    {
        row_counts[mm->x[i] + 1]++;
        if (mm->symmetricity && mm->x[i] != mm->y[i])
        {
            row_counts[mm->y[i] + 1]++;
        }
    }

    csr->xadj[0] = 0;
    for (long int i = 1; i <= N; i++)
    {
        csr->xadj[i] = csr->xadj[i - 1] + row_counts[i];
    }

    for (long int i = 0; i <= N; i++)
    {
        row_counts[i] = csr->xadj[i];
    }

    for (long int i = 0; i < mm->NNZ; i++)
    {
        int row = mm->x[i];
        int idx = row_counts[row]++;
        csr->adj[idx] = mm->y[i];
        if (!mm->binary) csr->values[idx] = mm->v[i];

        if (mm->symmetricity && row != mm->y[i])
        {
            int sym_row = mm->y[i];
            int sym_idx = row_counts[sym_row]++;
            csr->adj[sym_idx] = row;
            if (!mm->binary) csr->values[sym_idx] = mm->v[i];
        }
    }

    free(row_counts);
}

void printmm(struct mmdata *mm, const char *filename)
{
    if (!mm || !filename)
    {
        return;
    }

    FILE *f = fopen(filename, "w");
    if (!f)
    {
        perror("Failed to open output file");
        return;
    }

    fprintf(f, "%%%%MatrixMarket matrix coordinate %s %s\n",
            mm->binary ? "pattern" : "real",
            mm->symmetricity ? "symmetric" : "general");
    fprintf(f, "%ld %ld %ld\n", mm->N, mm->M, mm->NNZ);
    for (long int i = 0; i < mm->NNZ; i++)
    {
        if (!mm->binary && mm->v)
        {
            fprintf(f, "%d %d %.17g\n", mm->x[i] + 1, mm->y[i] + 1, mm->v[i]);
        }
        else
        {
            fprintf(f, "%d %d\n", mm->x[i] + 1, mm->y[i] + 1);
        }
    }
    fclose(f);
}

void freemm(struct mmdata *mm)
{
    if (!mm) return;
    free(mm->x);
    free(mm->y);
    free(mm->v);
    mm->x = NULL;
    mm->y = NULL;
    mm->v = NULL;
}
