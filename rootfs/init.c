#include <stdio.h>
#include <unistd.h>
#include <sys/mount.h>

int main(void) {
	//mounts
	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	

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
