#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *load(const char *path, int *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    int w, h, m;
    if (fscanf(f, "P6 %d %d %d", &w, &h, &m) != 3) { fclose(f); return NULL; }
    fgetc(f);
    *n = w * h;
    unsigned char *p = malloc((size_t)*n * 3);
    if (fread(p, 3, (size_t)*n, f) != (size_t)*n) { free(p); p = NULL; }
    fclose(f);
    return p;
}
static int cmpstr(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s REF_DIR NEW_DIR [-v]\n", argv[0]); return 2; }
    int verbose = argc > 3 && !strcmp(argv[3], "-v");
    DIR *d = opendir(argv[1]);
    if (!d) { perror(argv[1]); return 2; }
    char *names[4096];
    int nn = 0;
    struct dirent *e;
    while ((e = readdir(d)) && nn < 4096) { size_t l = strlen(e->d_name); if (l > 4 && !strcmp(e->d_name + l - 4, ".ppm")) names[nn++] = strdup(e->d_name); }
    closedir(d);
    qsort(names, nn, sizeof *names, cmpstr);
    static const int scale[3] = { 31, 63, 31 };
    long tot_px = 0, tot_diff = 0, tot_sum[3] = { 0, 0, 0 }, hist[65] = { 0 };
    int tot_max[3] = { 0, 0, 0 }, nframes = 0, ndiff = 0;
    for (int i = 0; i < nn; i++) {
        char pa[1024], pb[1024];
        snprintf(pa, sizeof pa, "%s/%s", argv[1], names[i]);
        snprintf(pb, sizeof pb, "%s/%s", argv[2], names[i]);
        int na = 0, nb = 0;
        unsigned char *a = load(pa, &na), *b = load(pb, &nb);
        nframes++;
        if (!a || !b || na != nb) { printf("%s: cannot compare\n", names[i]); free(a); free(b); continue; }
        long dpx = 0, sum[3] = { 0, 0, 0 };
        int mx[3] = { 0, 0, 0 };
        for (int p = 0; p < na; p++) {
            int pm = 0;
            for (int c = 0; c < 3; c++) {
                int va = (a[p * 3 + c] * scale[c] + 127) / 255, vb = (b[p * 3 + c] * scale[c] + 127) / 255;
                int df = abs(va - vb);
                sum[c] += df;
                if (df > mx[c]) mx[c] = df;
                if (df > pm) pm = df;
            }
            if (pm) { dpx++; hist[pm]++; }
        }
        if (dpx) {
            ndiff++;
            printf("%-28s %6ld px   max R%d G%d B%d   mean/diff-px R%.3f G%.3f B%.3f\n", names[i], dpx, mx[0], mx[1], mx[2],
                   (double)sum[0] / dpx, (double)sum[1] / dpx, (double)sum[2] / dpx);
            for (int c = 0; c < 3; c++) { tot_sum[c] += sum[c]; if (mx[c] > tot_max[c]) tot_max[c] = mx[c]; }
            tot_diff += dpx;
        }
        tot_px += na;
        free(a); free(b);
    }
    printf("TOTAL: %d frames, %d differ, %ld differing px of %ld;  max R%d G%d B%d;  mean over differing px R%.3f G%.3f B%.3f;  mean over all px R%.5f G%.5f B%.5f\n",
           nframes, ndiff, tot_diff, tot_px, tot_max[0], tot_max[1], tot_max[2],
           tot_diff ? (double)tot_sum[0] / tot_diff : 0, tot_diff ? (double)tot_sum[1] / tot_diff : 0, tot_diff ? (double)tot_sum[2] / tot_diff : 0,
           (double)tot_sum[0] / tot_px, (double)tot_sum[1] / tot_px, (double)tot_sum[2] / tot_px);
    if (verbose) for (int k = 1; k < 65; k++) if (hist[k]) printf("  max-channel diff %d: %ld px\n", k, hist[k]);
    return 0;
}
