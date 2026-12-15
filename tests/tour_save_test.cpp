#include "../src/tour_save.h"
#include <cassert>
#include <cstdlib>
#include <unistd.h>
int main(){
 char dir[]="/tmp/od-tour-XXXXXX";assert(mkdtemp(dir));
 char path[128];snprintf(path,sizeof(path),"%s/tour.done",dir);
 assert(!sawTour(path));assert(rememberTour(path));assert(sawTour(path));
 assert(unlink(path)==0);assert(rmdir(dir)==0);assert(!rememberTour(path));
}
