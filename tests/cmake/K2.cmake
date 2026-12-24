# The one booking module: its rules, all bookings against a made-up game (ledger), one look at the player's inventory (bag).
vinco_test(ledgertest SOURCES tests/ledgertest.cpp menu/game/ledger.cpp menu/game/bag.cpp menu/game/image.cpp ARGS ${S}/menu @WORK@ EHA)
vinco_test(bagtest SOURCES tests/bagtest.cpp menu/game/bag.cpp menu/game/image.cpp EHA)
