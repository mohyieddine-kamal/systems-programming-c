cmake_minimum_required(VERSION 3.20)
####
# The version number in previous line may be reduced if needed.
####

project(ensimalloc)

#########
# Gestion des équipes et variante du sujet / Team management and addition
#########


###
# Configuration de cmake et de C
###
enable_testing()
set(CMAKE_VERBOSE_MAKEFILE ON)

set(CMAKE_C_STANDARD 23)
set(CMAKE_CXX_STANDARD 23)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -Wall -Werror -fanalyzer -fsanitize=undefined -fsanitize-address-use-after-scope")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -Wall -Werror -fanalyzer -fsanitize-address-use-after-scope")

# Nom des auteurs comme un identifiant C (monoligne alpha)


#######
# Compilation standard avec googletest
#######

find_package(GTest REQUIRED)
include_directories(${GTEST_INCLUDE_DIRS})

##
# Si vous utilisé plusieurs fichiers, en plus de mem.c et les autres,
# pour votre allocateur il faut les ajouter ici
##
add_library(ensimalloc SHARED src/mem.c src/mem_internals.c src/mem_small.c src/mem_medium.c src/mem_large.c)

##
# Construction du programme de tests unitaires
##
add_executable(alloctest tests/alloctest.cc tests/test_mark.cc tests/test_generic.cc tests/test_buddy.cc tests/test_run_cpp.cc)
target_link_libraries(alloctest gtest gtest_main ensimalloc)
add_test(AllTestsAllocator alloctest)

# Test dans un processus séparé (a besoin d'une arena vierge)
add_executable(growthtest tests/test_medium_growth.cc)
target_link_libraries(growthtest gtest gtest_main ensimalloc)
add_test(MediumPoolGrowth growthtest)

##
# Ajout d'une cible pour lancer les tests de manière verbeuse
##
add_custom_target(check alloctest)

##
# Construction du shell
##
add_executable(memshell src/memshell.c)
target_link_libraries(memshell ensimalloc)
