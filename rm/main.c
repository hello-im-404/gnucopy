#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

void help_menu(){
	printf("help? seriously? fxck you.\n");
}

void no_flag(){
	printf("rm: missing operand\n");
	printf("Try: 'rm --help' for more information\n");
}

int main(int argc, char **argv){
	if(argc < 2){
		no_flag();
		return 1;
	}
	if(strcmp(argv[1], "--help") == 0){
	 	help_menu();
	}

	if(unlink(argv[1]) == -1){
		perror("rm");
	}

	return 0;
}
