/* Which kinds of Windows program may use a call. Here they all may. */
#ifndef WINAPI_FAMILY_PARTITION
#define WINAPI_PARTITION_APP 1
#define WINAPI_PARTITION_DESKTOP 1
#define WINAPI_PARTITION_GAMES 1
#define WINAPI_FAMILY_PARTITION(partitions) (partitions)
#endif
