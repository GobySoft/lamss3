# pLogger

*This section written by Claude*

MOOS's logger, from [essential-moos](https://github.com/themoos/essential-moos) `Essentials/pLogger` (`b897ea8`, 2018-05-25), imported with its history. Its license is the GNU General Public License, version 2 or later, as its source headers say; essential-moos has no separate license file. lamss3 carries it because the essential MOOS apps are not packaged; the `logging` mission component runs it in every subsystem with a MOOSDB.

Changes in lamss3: clang-format, a CMake file using `lamss_add_app`, and an unused signal-handler parameter left unnamed so it builds with `-Wextra -Werror`.
