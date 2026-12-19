// SPDX-License-Identifier: GPL-3.0-or-later
#include <getopt.h>
#include <stdio.h>
#include "deps.h"
#include "install.h"
#include "update.h"

static void usage(void)
{
    fputs("usage: th -u\n"
          "       th -e <package> [-n]\n"
          "       th -r <package> [-f]\n"
          "       th -h\n"
          "  -n, --dry-run   with -e: show what would be installed, install nothing\n"
          "  -f, --force     with -r: remove even if another package needs it\n"
          "  -u, --update    download the recipe repository ($TH_REPO_URL, https only)\n"
          "installs into $TH_ROOT (default: ./root); recipes: $TH_RECIPE_DIR (default: repo/recipes)\n", stderr);
}

int main(int argc, char **argv)
{
    static const struct option longopts[] = {
        {"update",  no_argument,       NULL, 'u'},
        {"enter",   required_argument, NULL, 'e'},
        {"remove",  required_argument, NULL, 'r'},
        {"dry-run", no_argument,       NULL, 'n'},
        {"force",   no_argument,       NULL, 'f'},
        {"help",    no_argument,       NULL, 'h'},
        {0, 0, NULL, 0},
    };

    const char *enter = NULL, *remove_pkg = NULL;
    int dry_run = 0, force = 0, update = 0;
    int opt;

    while ((opt = getopt_long(argc, argv, "ue:r:nfh", longopts, NULL)) != -1) {
        switch (opt) {
        case 'u':
            update = 1;
            break;
        case 'e':
            enter = optarg;
            break;
        case 'r':
            remove_pkg = optarg;
            break;
        case 'n':
            dry_run = 1;
            break;
        case 'f':
            force = 1;
            break;
        case 'h':
            usage();
            return 0;
        default:
            usage();
            return 1;
        }
    }

    if ((update + (enter != NULL) + (remove_pkg != NULL)) > 1) {
        fputs("th: use only one of -u, -e and -r\n", stderr);
        return 1;
    }
    if (update)
        return th_update();
    if (enter)
        return th_enter_with_deps(enter, dry_run);
    if (remove_pkg)
        return th_remove(remove_pkg, th_root(), force);

    usage();
    return 1;
}
