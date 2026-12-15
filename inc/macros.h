#ifndef MACROS_H
#define MACROS_H

#include <stddef.h>

#define RETURN_IF_FALSE(condition, retval)                                                         \
    do {                                                                                           \
        if (!(condition))                                                                          \
            return (retval);                                                                       \
    } while (0)

#define RETURN_IF_TRUE(condition, retval)                                                          \
    do {                                                                                           \
        if (condition)                                                                             \
            return (retval);                                                                       \
    } while (0)

#define RETURN_IF_NULL(pointer, retval)                                                            \
    do {                                                                                           \
        if ((pointer) == NULL)                                                                     \
            return (retval);                                                                       \
    } while (0)

#define ERROR_IF_FALSE(condition)                                                                  \
    do {                                                                                           \
        if (!(condition))                                                                          \
            Error_Handler();                                                                       \
    } while (0)

#endif // MACROS_H
