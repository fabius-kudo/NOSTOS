NOSTOS PROJECT - OS 2026/2027
authors:
    names: Daiki Fabius Kudo, Elvar Nói Leistner
    logins: daikifabius.kudo, elvarnoi.Leistner

Usage:

make odysseus, make island, make ithaca     : builds one executable (in the project root).
make all                                    : builds all three.
make clean                                  : removes the objects and executables.

Execution examples:
Assuming there exists the directories dat/, str_files/ and 'Island Stock'/ for the config files
Each Odysseus needs its own config file in dat/ and its own folder in str_files/
Normal:

montserrat (172.16.214.21):
./ithaca dat/ithaca.dat dat/voyages.dat
./island dat/thrinacia.dat Island\ Stock/Thrinacia.db
./odysseus dat/polyphemus.dat
./odysseus dat/eumaeus.dat

matagalls (172.16.214.20):
./island dat/aeaea.dat Island\ Stock/Aeaea.db
./island dat/aeolia.dat Island\ Stock/Aeolia.db
./odysseus dat/telemachus.dat

puigpedros (172.16.214.18):
./island dat/scheria.dat Island\ Stock/Scheria.db
./island dat/ogygia.dat Island\ Stock/Ogygia.db
./island dat/ismarus.dat Island\ Stock/Ismarus.db
./odysseus dat/penelope.dat


With valgrind (full):

valgrind --leak-check=full --show-leak-kinds=all ./ithaca dat/ithaca.dat dat/voyages.dat
valgrind --leak-check=full --show-leak-kinds=all ./odysseus dat/polyphemus.dat
valgrind --leak-check=full --show-leak-kinds=all ./island dat/aeaea.dat Island\ Stock/Aeaea.db