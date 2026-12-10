# General Guideliens

NEVER USE END-OF-LINE COMMENTS! Always replace them with comments on the line above.

The project should allocate as much of its memory as possible up front in a large block allocation, and then assign chunks of that memory for use by the simulation while it runs. It should not run constant aollcations during the running of the application.

# Project Guidelines

The Player is never given any "behind the scenes" information related to the status of the world. All of their information needs to come from in-game sources. For instance, they cannot be given status for the other tribes on their menu screen. They need to observe the other tribe. It is possible for them to receive a report of information that was gathered by one of their agents, but this agent needs to actually directly observe what it is reporting.

