#ifndef EALIB_MACROS_H
#define EALIB_MACROS_H

#define EALIB_CAT_IMPL(a, b)       a##b
#define EALIB_CAT(a, b)            EALIB_CAT_IMPL(a, b)

#define EALIB_CAT3_IMPL(a, b, c)   a##b##c
#define EALIB_CAT3(a, b, c)        EALIB_CAT3_IMPL(a, b, c)

#endif /* EALIB_MACROS_H */
