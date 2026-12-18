// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/wait.h>


static int run(const char *path, char *const argv[]) {
  pid_t pid = fork();
  if(pid == 0) {
    execv(path,argv);
    perror(path); //only if reach exec failed
    _exit(127);

  }

  int status;
  waitpid(pid, &status, 0);
  return status;

}


int main(void) {
	//mounts
	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	

  //Wifi
  

  char *lo_up[] = {"ip", "link", "set", "lo", "up", NULL};
  char *eth_up[] = {"ip", "link", "set", "eth0", "up", NULL};
  char *dhcp[] = {"udhcpc", "-i", "eth0", "-q", NULL};

  run("/bin/ip", lo_up);
  run("/bin/ip", eth_up);
  run("/bin/udhcpc", dhcp);


	//silence
	FILE *f = fopen("/proc/sys/kernel/printk", "w");
	if(f) { fputs("1\n", f); fclose(f); }

	//Welcome Text
	printf("Hello From Protactinium and Welcome call us Protact!\n");

	//Boot into sh/bash
	execl("/bin/setsid", "setsid", "/bin/cttyhack", "/bin/sh", (char *)NULL);

	perror("exec sh failed"); //only if execl fails
	
	//Do not delete will cause sys crash!
	while(1) pause();
}
