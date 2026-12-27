#include "game/scenery.h"

/* How much memory the packets of a mesh take. The port's renderer keeps the triangles itself, but a node has to have
 * some, and frees it. */
int func_00155248(cModelNode* node) {
    (void)node;
    return 16;
}

int func_00155138(cModelNode* node) {
    return func_00155248(node);
}

/* These set which of the vector unit's programs draw a mesh and a model, and the chip's registers for its textures.
 * The port has none of them. */
void func_00155AE8(void* node, int program, int frame) {
}
void func_00155BE8(void* model, int program, int frame) {
}
int func_00148BD8(cModelNode* node, int priority, int pass, int mode) {
    return 0;
}

/* The packet for a whole model, which goes ahead of those of its meshes */
void cModel_queuePacket(cModel* self, short priority) {
}
