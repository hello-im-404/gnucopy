#include <stdio.h>

int main(int argc, char **argv){

	for(int i = 1; i < argc; i++){
		FILE *f = fopen(argv[i], "w");
		if(!f){
			perror("touch");
			continue;
		}
		fclose(f);
	}

	return 0;
}
