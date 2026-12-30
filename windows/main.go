// Ship Builder for Windows: the pages of the app are inside this file, and a window of
// Microsoft Edge shows them. Nothing leaves the computer.
package main

import (
	"embed"
	"fmt"
	"io/fs"
	"mime"
	"net"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

//go:embed all:web
var files embed.FS

// The designs are saved for this address, so it always stays the same.
const address = "127.0.0.1:47831"

func browser() string {
	list := []string{}
	for _, root := range []string{os.Getenv("ProgramFiles(x86)"), os.Getenv("ProgramFiles"), os.Getenv("LOCALAPPDATA")} {
		if root != "" {
			list = append(list, filepath.Join(root, `Microsoft\Edge\Application\msedge.exe`),
				filepath.Join(root, `Google\Chrome\Application\chrome.exe`))
		}
	}
	if test := os.Getenv("SHIPBUILDER_BROWSER"); test != "" {
		list = append([]string{test}, list...)
	}
	for _, path := range list {
		if _, err := os.Stat(path); err == nil {
			return path
		}
	}
	return ""
}

func openWindow() *exec.Cmd {
	path := browser()
	if path == "" {
		return nil
	}
	config, err := os.UserConfigDir()
	if err != nil {
		config = os.TempDir()
	}
	args := []string{"--app=http://" + address + "/", "--user-data-dir=" + filepath.Join(config, "ShipBuilder"),
		"--no-first-run", "--no-default-browser-check", "--start-maximized"}
	if extra := os.Getenv("SHIPBUILDER_ARGS"); extra != "" {
		args = append(strings.Fields(extra), args...)
	}
	cmd := exec.Command(path, args...)
	if cmd.Start() != nil {
		return nil
	}
	return cmd
}

func main() {
	mime.AddExtensionType(".js", "text/javascript")
	mime.AddExtensionType(".mjs", "text/javascript")
	mime.AddExtensionType(".wasm", "application/wasm")
	mime.AddExtensionType(".webp", "image/webp")
	mime.AddExtensionType(".woff2", "font/woff2")
	listener, err := net.Listen("tcp", address)
	if err != nil {
		// It is open already. Another window can use the same one.
		if cmd := openWindow(); cmd != nil {
			cmd.Wait()
		}
		return
	}
	web, _ := fs.Sub(files, "web")
	server := http.FileServer(http.FS(web))
	go http.Serve(listener, http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Host != address {
			http.Error(w, "no", http.StatusForbidden)
			return
		}
		w.Header().Set("Cache-Control", "no-store")
		server.ServeHTTP(w, r)
	}))
	start := time.Now()
	cmd := openWindow()
	if cmd == nil {
		// Without Edge and Chrome, the normal browser shows it for a day.
		if runtime.GOOS == "windows" {
			exec.Command("rundll32", "url.dll,FileProtocolHandler", "http://"+address+"/").Start()
		} else {
			fmt.Println("http://" + address + "/")
		}
		time.Sleep(24 * time.Hour)
		return
	}
	cmd.Wait()
	// Some versions of Edge hand the window to another process and end at once.
	if time.Since(start) < 5*time.Second {
		time.Sleep(12 * time.Hour)
	}
}
