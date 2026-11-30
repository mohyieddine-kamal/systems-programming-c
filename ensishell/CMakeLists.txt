cmake_minimum_required(VERSION 3.20)
####
# The version number in previous line may be reduced if needed. I used
# the default in cmake tutorial (oct 2021)
####

project(Ensishell)
enable_testing()

# Variante du sujet traitée : 3 = "Temps de calcul ; Pipes multiples"
set(VARIANTE_SUJET 3)

# Use the 2017-2018 C standard with GNU extensions ("99" instead
# should work too with this skeleton)
set(CMAKE_C_STANDARD 17)
# affiche les commandes du makefile par défaut (exposer les étudiants
# à ce que fait le makefile pour eux)
set(CMAKE_VERBOSE_MAKEFILE ON)

#######
# Les tests utilisent ruby + minitest (gem install minitest)
#######
execute_process(COMMAND gem which minitest RESULT_VARIABLE GEM_MINITEST OUTPUT_QUIET ERROR_QUIET)
if (NOT ${GEM_MINITEST} EQUAL 0)
  message(WARNING "ruby minitest introuvable : 'gem install minitest' pour lancer les tests")
endif ()

#######
# Detect Guile using guile-config
# thus use the default "guile"
# guile-config is available in guile-2.2-dev and guile-3.0-dev

execute_process(COMMAND guile-config compile
  OUTPUT_STRIP_TRAILING_WHITESPACE
  OUTPUT_VARIABLE GUILE_CFLAGS)
execute_process(COMMAND guile-config link
  OUTPUT_STRIP_TRAILING_WHITESPACE
  OUTPUT_VARIABLE GUILE_LDFLAGS)

# If libguile is apparently not available, disable SCHEME support
set(USE_GUILE 1)
if ("${GUILE_LDFLAGS}" STREQUAL "")
  message(WARNING "** LIMITATION ** libguile n'est pas installé (ou détecté), désactive GUILE / libguile seems unvailable, disabling SCHEME support")
  set(USE_GUILE 0)
endif()

####
# Detect if gnu readline header is present, otherwise use internal readline
####
find_path(READLINE_PATH "include/readline/readline.h")
if (NOT "${READLINE_PATH}" STREQUAL "")
  set(USE_GNU_READLINE 1)
  set(READLINE_LDFLAGS readline history)
else()
  set(USE_GNU_READLINE 0)
  set(READLINE_LDFLAGS)
endif()


# Debug build
set(CMAKE_VERBOSE_MAKEFILE ON)
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} ${GUILE_CFLAGS} -Wall -Wextra")
if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
  set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -fanalyzer")
endif()

#########
# Gestion des variantes
#########
configure_file (
  src/variante.h.in
  ${CMAKE_SOURCE_DIR}/src/variante.h
)
#########
# Fin de gestion des variantes
#########

##
# Si vous utilisez plusieurs fichiers, en plus de ensishell.c, pour votre
# shell il faut les ajouter ici
##
add_executable(ensishell src/readcmd.c src/ensishell.c)
target_link_libraries(ensishell ${READLINE_LDFLAGS} ${GUILE_LDFLAGS})

##
# Programme de test
##
add_test(UnitShellTests ${CMAKE_SOURCE_DIR}/tests/allShellTests.rb)

##
# Ajout d'une cible pour lancer les tests de manière verbeuse
##
add_custom_target(check ${CMAKE_SOURCE_DIR}/tests/allShellTests.rb)
