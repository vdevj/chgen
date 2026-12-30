#include "chgen_macros.h"
#include "private/a.h"
#include "public/a.h"
#include "package/a.h"
#include "public/net/b.h"
#include "public/net/b.h" // @pub
#include "public/net/b.h" // @pkg
#include "package/net/b.h"
#include "package/net/b.h" // @pub
#include "package/net/b.h" // @pvt
#include "private/net/b.h"
#include "public/handwritten.h"
#include <stdio.h>
