#include <stdio.h>
#include <string.h>

#define SIZE(x) ((sizeof(x) / sizeof(argv)[0]))

int main(int argc, char **argv){
	int newline = 1; 
	int start = 1;

	if(argc > 1 && strcmp(argv[1], "-n") == 0){
		newline = 0;
		start = 2;
	}

	for(int i = start; i < argc; i++){
		printf("%s", argv[i]);
		if(i < argc - 1) printf(" ");
	}

	if(newline) printf("\n");
	return 0;

	return 0;
}
