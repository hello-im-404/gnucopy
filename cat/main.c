#include <stdio.h>

int main(int argc, char **argv){
    if(argc < 2) {
		int c;
		while ((c = getchar()) != EOF){
			putchar(c);	
		}
	}

	for(int i = 1; i < argc; i++){
	    FILE *f = fopen(argv[1], "r");
        if(!f){
            perror("cat");
            continue;
        }

        int c;
        while((c = fgetc(f)) != EOF){
            putchar(c);
        }
        fclose(f);
	}
					

	return 0;
}



