#include <stdio.h>


int main(void){
    char str[1024];
    char str2[1024];

    printf("Enter string 1: ");
    scanf("%1023s", str);

    printf("Enter string 2: ");
    scanf("%1023s", str2);

    if(str == str2){
        printf("Strings are equal\n");
    }
    else{
        printf("Strings are not equal\n");
    }


    return 0;
}
