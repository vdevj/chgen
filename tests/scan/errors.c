OPQ struct a { int x; };
PUB PKG int b;
PVT OPQ struct c { int x; };
PUB PUB int d;
PUB DEFINE_LIST(int);
void f(void) {
    PUB int inside;
}
// @pub

#define E 1
int g; // @pub
// @pub
#define H 1 // @pkg
PUB struct MACRO name { int x; };
PUB int after;
PUB
