#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>

void usage(){
	printf("sleep: missing operand\n");
	printf("Trye 'sleep --help' for more information.\n");
}

int main(int argc, char **argv){

	if(argc < 2) usage(); return 1;

	sleep(atoi(argv[1]));
}
