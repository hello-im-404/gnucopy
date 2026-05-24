#include <stdio.h>

int main(){
	int len = 0;
	char str[1024];
	printf("Enter str: ");
	scanf("%1023s", &str);
	

	while(str != '\0'){ 
		len++;
	}
	printf("%d\n", len);
}
