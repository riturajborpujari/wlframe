#include <stdlib.h>
#include <unistd.h>

int memfd(size_t size)
{
	char template[] = "/tmp/file-XXXXXX";
	int fd = mkstemp(template);
	if (fd < 0) {
		return -1;
	}

	unlink(template);

	if (ftruncate(fd, size) < 0) {
		close(fd);
		return -1;
	}

	return fd;
}
