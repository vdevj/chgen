#ifdef A
PUB int f(int a) {
#else
PUB int f(long a) {
#endif
    return 0;
}
PUB int g
#ifdef A
    = 1
#endif
    ;
PUB int fine;
PUB int unclosed(void) {
