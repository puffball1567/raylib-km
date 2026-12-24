# Quiz

Answer ten questions, each within ten seconds. Click an answer, press 1 to
4, or choose with the arrow keys and press Space. Fast answers and answers in
a row score more, and the best score is kept.

<DemoPlayer name="quiz" title="Quiz" poster="/images/quiz.gif" />

This example shows questions read from a text file, shuffling, a time limit,
buttons for the mouse and the keyboard, wrapped text, and a best score that
is saved. The source is
[`examples/quiz`](https://github.com/puffball1567/raylib-km/tree/main/examples/quiz):

| File | Contents |
|---|---|
| `assets/questions.txt` | The questions, as text. |
| `quiz.km` | Reading and shuffling the questions, the rules and the score. |
| `main.km` | The buttons, input, drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## Questions in a text file

Each question is a line of text and four answers, the right answer first,
and a blank line ends it. New questions need no change to the program.

```text
Which planet is closest to the Sun?
Mercury
Venus
Mars
Earth
```

`loadFileText` reads the file, and the program splits it into lines. A file
with a mistake, such as a question with three answers, is an error that
names the question.

<<< @/../examples/quiz/quiz.km#questions{ts}

## Shuffling

Each round takes ten of the questions in a random order, and shows each
question's answers in a random order, so the right answer is not always
first. The Fisher-Yates shuffle gives every order the same chance.

<<< @/../examples/quiz/quiz.km#shuffle{ts}

## Time, answers and score

The quiz is in one of four states: the title, asking a question, showing the
right answer, and the results.

<<< @/../examples/quiz/quiz.km#rules{ts}

<<< @/../examples/quiz/quiz.km#update{ts}

<<< @/../examples/quiz/quiz.km#score{ts}

<<< @/../examples/quiz/quiz.km#rank{ts}

The best score is saved in a file with `saveFileText`. In a browser, the
page lists the file in the loader's `saves` option, so the best score is
still there when the page is opened again; see
[Web](../web.md#saved-files).

<<< @/../examples/quiz/quiz.km#best{ts}

## Buttons for the mouse and the keyboard

One function places the four answers. Drawing the buttons and testing the
mouse against them use the same rectangles, so they always agree.

<<< @/../examples/quiz/main.km#layout{ts}

The cursor follows the mouse when it moves, and the arrow keys move it two by
two: `^ 1` switches between left and right, and `^ 2` between top and bottom.

<<< @/../examples/quiz/main.km#input{ts}

## Wrapping text

raylib's `drawText` draws one line. `wrapText` breaks a question into lines
that fit the card, measuring each line with `measureText`.

<<< @/../examples/quiz/main.km#wrap{ts}

## Drawing

The time bar turns from green to red as time runs out. After an answer, the
right answer turns green and a wrong choice red, and the verdict grows into
place.

<<< @/../examples/quiz/main.km#draw{ts}

## The main loop

<<< @/../examples/quiz/main.km#loop{ts}

## Run it

In a clone of the repository, run it from its directory, where it finds
`assets/` and writes `quiz-best.txt`:

```sh
cd examples/quiz
keika run main.km
```

Ideas to try: add categories in the file and let the player choose one, show
a picture with some questions, or play sounds for right and wrong answers.
