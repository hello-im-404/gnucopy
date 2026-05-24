#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

int main(void){
	char *pname = getcwd(NULL, 0);

	if(!pname) return 1;
	printf("%s\n", pname);
}
