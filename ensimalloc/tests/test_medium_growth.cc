/*
 * Test lancé dans un exécutable séparé : il a besoin d'une arena vierge.
 * La toute première allocation "medium" est la plus grande possible :
 * le bloc nécessaire (2^18 octets avec les marques) est plus grand que
 * le premier pool (2^17), le pool doit donc être agrandi plusieurs fois.
 */
#include <gtest/gtest.h>
#include <string.h>
#include "../src/mem.h"
#include "../src/mem_internals.h"

TEST(MediumGrowth, largestFirstAllocation) {
  constexpr unsigned long SIZE = LARGEALLOC - 1;

  char *p = (char *)emalloc(SIZE);
  ASSERT_NE(p, nullptr);
  memset(p, 0xAB, SIZE); // toute la zone doit être utilisable
  ASSERT_EQ(p[0], (char)0xAB);
  ASSERT_EQ(p[SIZE - 1], (char)0xAB);
  efree(p);

  // Une allocation de même taille doit réutiliser le bloc libéré
  char *q = (char *)emalloc(SIZE);
  ASSERT_EQ(q, p);
  efree(q);
}
