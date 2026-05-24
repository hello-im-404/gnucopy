#include <stdlib.h>

void main(void){
	system("getent passwd $(grep '^Uid:' /proc/self/status | awk '{print $2}') | cut -d: -f1");
}
