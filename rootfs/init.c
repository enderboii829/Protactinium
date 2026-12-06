#include <stdio.h>
#include <unistd.h>
#include <sys/mount.h>

int main(void) {
	//mounts
	mount("proc", "/proc", "proc", 0, NULL);
	mount("sysfs", "/sys", "sysfs", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);


	//Welcome Text
	printf("Hello From Protactinium and Welcome call us Protact!\n");

	//sh
	execl("/bin/setsid", "setsid", "/bin/cttyhack", "/bin/sh", "sh", (char *)NULL);

	perror("exec sh failed"); //only if execl fails

	while(1) pause();
}
