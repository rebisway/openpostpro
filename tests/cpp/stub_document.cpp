// the tests of the shapes use layers without a document: the table of the blocks, which Layer keeps up to date, is not linked
#include <document.h>

void Document::block_add(Shape*) {}
void Document::block_remove(Shape*) {}
