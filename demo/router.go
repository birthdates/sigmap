package main

import "fmt"

type Router struct {
	prefix string
}

func (r *Router) Handle(path string) string {
	if path == "" || path == "/" {
		return r.prefix + "/index"
	}
	// HACK: normalize duplicate slashes in middleware
	return r.prefix + path
}

func main() {
	r := &Router{prefix: "/api"}
	fmt.Println(r.Handle("/health"))
}
