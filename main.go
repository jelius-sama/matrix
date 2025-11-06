// gmatrix.go
//
// Minimal Matrix-style rain using half-width katakana, implemented with tcell.
// Usage: go run gmatrix.go
//
// Requires:
//   go get github.com/gdamore/tcell/v2
//
// Inspired by cmatrix -c behavior but avoids ncurses pitfalls by using tcell.

package main

import (
	"log"
	"math/rand"
	"os"
	"os/signal"
	"time"

	"github.com/gdamore/tcell/v2"
)

type Column struct {
	x        int
	yHeads   []int // current head positions (can have multiple heads per column)
	lengths  []int // length of each head's tail
	speed    int   // speed: ticks per move (lower = faster)
	tick     int   // internal tick counter
	lastMove int
}

func main() {
	// Seed RNG
	rand.Seed(time.Now().UnixNano())

	// Create screen
	s, err := tcell.NewScreen()
	if err != nil {
		log.Fatalf("failed to create screen: %v", err)
	}
	if err := s.Init(); err != nil {
		log.Fatalf("failed to init screen: %v", err)
	}
	defer s.Fini()

	// Setup signal handler so ctrl-c restores terminal
	c := make(chan os.Signal, 1)
	signal.Notify(c, os.Interrupt)
	go func() {
		<-c
		s.Fini()
		os.Exit(0)
	}()

	// Colors (use RGB for smoother fade if terminal supports truecolor)
	// We'll build a fade palette from bright to dim.
	colors := []tcell.Color{
		tcell.NewHexColor(0x99ff99), // head (bright green)
		tcell.NewHexColor(0x77dd77),
		tcell.NewHexColor(0x55bb55),
		tcell.NewHexColor(0x339933),
		tcell.NewHexColor(0x1f661f), // dim
	}

	bg := tcell.NewRGBColor(0x00, 0x00, 0x00)
	defaultStyle := tcell.StyleDefault.Background(bg)

	// Halfwidth katakana characters (U+FF66..U+FF9D) and some extras used by cmatrix
	// These are half-width block kana that cmatrix uses in -c mode.
	kanaRunes := []rune{
		'ｱ', 'ｲ', 'ｳ', 'ｴ', 'ｵ',
		'ｶ', 'ｷ', 'ｸ', 'ｹ', 'ｺ',
		'ｻ', 'ｼ', 'ｽ', 'ｾ', 'ｿ',
		'ﾀ', 'ﾁ', 'ﾂ', 'ﾃ', 'ﾄ',
		'ﾅ', 'ﾆ', 'ﾇ', 'ﾈ', 'ﾉ',
		'ﾊ', 'ﾋ', 'ﾌ', 'ﾍ', 'ﾎ',
		'ﾏ', 'ﾐ', 'ﾑ', 'ﾒ', 'ﾓ',
		'ﾔ', 'ﾕ', 'ﾖ',
		'ﾗ', 'ﾘ', 'ﾙ', 'ﾚ', 'ﾛ',
		'ﾜ', 'ｦ', 'ﾝ',
		'ｧ', 'ｨ', 'ｩ', 'ｪ', 'ｫ', 'ｯ', 'ｬ', 'ｭ', 'ｮ',
		'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
		'@', '#', '$', '%', '&', '*',
	}

	// initial screen size
	w, h := s.Size()

	// columns (one per screen column)
	cols := make([]*Column, w)
	for x := 0; x < w; x++ {
		cols[x] = &Column{
			x:       x,
			yHeads:  []int{},
			lengths: []int{},
			speed:   rand.Intn(3) + 1, // speed variation 1..3
		}
		// populate with occasional initial heads
		if rand.Float64() < 0.05 {
			cols[x].yHeads = append(cols[x].yHeads, rand.Intn(h))
			cols[x].lengths = append(cols[x].lengths, rand.Intn(h/3)+3)
		}
	}

	// main loop timing
	ticker := time.NewTicker(40 * time.Millisecond) // base tick (25 FPS)
	defer ticker.Stop()

	// Clear screen and set background
	s.Clear()

	// helper: draw a rune at (x,y) with color index (0=head..n)
	drawRune := func(x, y int, r rune, colorIdx int, bold bool) {
		if x < 0 || x >= w || y < 0 || y >= h {
			return
		}
		st := defaultStyle
		if colorIdx < 0 {
			colorIdx = len(colors) - 1
		}
		if colorIdx >= len(colors) {
			colorIdx = len(colors) - 1
		}
		st = st.Foreground(colors[colorIdx])
		if bold {
			st = st.Bold(true)
		}
		s.SetContent(x, y, r, nil, st)
	}

	// helper: draw space (clears cell)
	clearCell := func(x, y int) {
		if x < 0 || x >= w || y < 0 || y >= h {
			return
		}
		s.SetContent(x, y, ' ', nil, defaultStyle)
	}

	// core update
	for {
		select {
		case <-ticker.C:
			// handle resize
			nw, nh := s.Size()
			if nw != w || nh != h {
				// recreate columns when width changes
				newCols := make([]*Column, nw)
				for x := 0; x < nw; x++ {
					if x < w {
						newCols[x] = cols[x]
						newCols[x].x = x
					} else {
						newCols[x] = &Column{x: x, speed: rand.Intn(3) + 1}
						if rand.Float64() < 0.04 {
							newCols[x].yHeads = append(newCols[x].yHeads, rand.Intn(nh))
							newCols[x].lengths = append(newCols[x].lengths, rand.Intn(nh/3)+3)
						}
					}
				}
				cols = newCols
				w, h = nw, nh
				// clear new screen
				s.Clear()
			}

			// Occasionally spawn new heads
			for x := 0; x < w; x++ {
				if rand.Float64() < 0.02 {
					cols[x].yHeads = append(cols[x].yHeads, rand.Intn(h))
					cols[x].lengths = append(cols[x].lengths, rand.Intn(h/3)+3)
				}
			}

			// Update each column
			for _, col := range cols {
				col.tick++
				// move only when tick % speed == 0
				if col.tick%col.speed != 0 {
					continue
				}
				// for each head in this column: advance it
				removeIdx := []int{}
				for i := range col.yHeads {
					col.yHeads[i] = (col.yHeads[i] + 1) % (h + col.lengths[i]*2) // allow wrap beyond screen so tails fade
					// if head is far past screen (y > h + length) then remove
					if col.yHeads[i] > h+col.lengths[i] {
						removeIdx = append(removeIdx, i)
					}
				}
				// remove finished heads
				if len(removeIdx) > 0 {
					newHeads := []int{}
					newLens := []int{}
					for i := range col.yHeads {
						keep := true
						for _, r := range removeIdx {
							if r == i {
								keep = false
								break
							}
						}
						if keep {
							newHeads = append(newHeads, col.yHeads[i])
							newLens = append(newLens, col.lengths[i])
						}
					}
					col.yHeads = newHeads
					col.lengths = newLens
				}
				// occasionally spawn an extra head in a column
				if rand.Float64() < 0.002 {
					col.yHeads = append(col.yHeads, 0)
					col.lengths = append(col.lengths, rand.Intn(h/3)+3)
				}
			}

			// Draw frame: clear only cells that need clearing and draw new ones
			// For simplicity we redraw entire screen each frame (still fast)
			for x := 0; x < w; x++ {
				// Build a column buffer with default clear
				colBuf := make([]rune, h)
				colAttr := make([]int, h) // color idx: 0..n for intensity, -1 = empty
				for y := 0; y < h; y++ {
					colBuf[y] = ' '
					colAttr[y] = -1
				}

				// for each head in this column, stamp its trail into colBuf
				for hi := range cols[x].yHeads {
					headY := cols[x].yHeads[hi]
					length := cols[x].lengths[hi]
					// tail runs behind head; we want head bright and tail fading
					for t := 0; t < length; t++ {
						pos := headY - t
						if pos < 0 || pos >= h {
							continue
						}
						// compute intensity: head t==0 brightest
						fadeIdx := 0
						// map t to color index (0..len(colors)-1)
						if length > 1 {
							fadeIdx = (t * (len(colors) - 1) / (length - 1))
						}
						// clamp so head is idx 0
						if fadeIdx < 0 {
							fadeIdx = 0
						}
						if fadeIdx >= len(colors) {
							fadeIdx = len(colors) - 1
						}
						// head rune (use bright/white if desired)
						r := pickRune(kanaRunes)
						colBuf[pos] = r
						colAttr[pos] = fadeIdx
					}
				}

				// write final column to screen
				for y := 0; y < h; y++ {
					if colAttr[y] == -1 {
						// clear cell (space with default background) to avoid block artefacts
						clearCell(x, y)
					} else {
						// head (t==0) should be brightest, but we don't know t. Approx: if attr==0 make bold
						bold := colAttr[y] == 0
						drawRune(x, y, colBuf[y], colAttr[y], bold)
					}
				}
			}

			s.Show()

		}
	}
}

// pickRune returns a random rune from provided slice
func pickRune(runes []rune) rune {
	return runes[rand.Intn(len(runes))]
}
