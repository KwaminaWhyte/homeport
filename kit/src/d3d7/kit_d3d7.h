/* Direct3D 3 to 7 in front of the kit's DirectDraw. */
#ifndef KIT_D3D7_H
#define KIT_D3D7_H

#ifdef __cplusplus
extern "C" {
#endif

/* From now on DirectDrawCreate, DirectDrawCreateEx and DirectDrawCreateClipper give objects that have Direct3D too. Nothing
 * else happens here: Vulkan starts with the first of those objects. It may be called more than once.
 * A program that uses kit_use_d3d7(<program>) never calls this: it is on from the start. A program that finds out only when it
 * runs whether it needs 3D uses kit_use_d3d7(<program> AT_RUN_TIME) and calls this before its first DirectDraw object;
 * until then DirectDraw is the same as without this library. */
void kit_d3d7_enable(void);

#ifdef __cplusplus
}
#endif

#endif
