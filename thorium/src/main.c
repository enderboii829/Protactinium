// SPDX-License-Identifier: GPL-3.0-or-later
#include <getopt.h>
#include <stdio.h>
#include "enter.h"
#include "install.h"

static void usage(void)
{
    fputs("usage: th -e <package>\n"
          "       th -r <package>\n"
          "       th -h\n"
          "installs into $TH_ROOT (default: ./root)\n", stderr);
}

int main(int argc, char **argv)
{
    static const struct option longopts[] = {
        {"enter",  required_argument, NULL, 'e'},
        {"remove", required_argument, NULL, 'r'},
        {"help",   no_argument,       NULL, 'h'},
        {0, 0, NULL, 0},
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "e:r:h", longopts, NULL)) != -1) {
        switch (opt) {
        case 'e':
            return th_enter(optarg);
        case 'r':
            return th_remove(optarg, th_root());
        case 'h':
            usage();
            return 0;
        default:
            usage();
            return 1;
        }
    }

    usage();
    return 1;
}