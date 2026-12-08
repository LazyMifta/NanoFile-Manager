# AI Usage Log

**Our Team Rule:** AI was used as a helper to give us a starting base, suggest improvements, and help us fix bugs. We did not rely on AI alone, our team wrote, edited, tested, and understands all parts of the submitted code.

**AI Tool Used:** Claude (Anthropic), Chatgpt, Gemini 

## How We Used AI

| Step | What We Asked AI | What AI Gave Us | What Our Team Did |
|------|------------------|------------------|-------------------|
| **1. Project Idea** | Ideas for a Linux OS lab project | A few project options; we picked a terminal file manager | Chose the features we wanted to build and planned how the app should work. |
| **2. Project Base** | A basic starting structure and `Makefile` for a C file manager | A simple starter template and basic file layout | Used it as a base, then wrote our own functions, menus, and file handling logic. |
| **3. Improving Code** | Tips on handling Linux file permissions and edge cases | Suggestions on checking file errors and cleaning up memory | Updated our code to handle permission errors safely and improved how files are listed and copied. |
| **4. Bug Fixing** | Help understanding segmentation faults and compiler warnings | Explanations of why the errors happened | Found the bugs in our code, fixed them ourselves, and tested everything on Ubuntu. |
| **5. Documentation** | Grammar and formatting check for our `md files` and guides | Cleaner wording and layout tips | Reviewed everything to make sure it matched how our program actually works. |

## Team Contributions

| Member | What We Worked On | Main Changes Made | Testing |
|--------|-------------------|-------------------|---------|
| **Miftahul Islam Fahim** | Core file operations (`main.c`, `fileops.c`, `Makefile`) | Built the main loop, directory reading, and file copy/move/delete features on top of the starter base. | Compiled with `gcc`, tested all file commands on Ubuntu, and checked for crashes. |
| **Nafisha Choudhury** | Terminal interface & helpers (`ui.c`, `utils.c`, `tests/`) | Designed the terminal display, keyboard controls, file size/permission formatting, and test cases. | Ran the test suite (`make test`), tested large folders, and checked restricted system folders. |

## Things AI Got Wrong That We Fixed

- **Crashed on restricted folders:** The starter examples didn't check permissions properly, so opening folders like `/root` crashed the program. We added error checks so it shows a warning instead.
- **Short file paths:** AI used small fixed buffers for file paths, which cut off long folder names. We updated them to handle full Linux path lengths.
- **Terminal display glitches:** When exiting the program early, the terminal cursor and input settings sometimes broke. We added cleanup code so the terminal always returns to normal on exit.