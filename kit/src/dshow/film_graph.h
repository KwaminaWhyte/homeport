// What a multimedia stream needs of the graph that plays its file. The graph keeps the time and the sound; the pictures go to
// whoever asks, and not to a window.
#ifndef KIT_FILM_GRAPH_H
#define KIT_FILM_GRAPH_H

#include "film.h"

#include <windows.h>
#include <dshow.h>

extern "C" HRESULT kit_make_film_graph(const GUID *iid, IUnknown *outer, void **out, const char **type);
void film_graph_stream(IGraphBuilder *graph, bool sound, HANDLE ended); // before RenderFile; ended is set at the end of the film
const FilmFacts &film_graph_facts(IGraphBuilder *graph);
double film_graph_time(IGraphBuilder *graph);
double film_graph_next(IGraphBuilder *graph); // when the next picture is due; below 0 after the last one
bool film_graph_picture(IGraphBuilder *graph, double seconds, FilmPicture *out); // the newest up to then; false when there is none yet

#endif
