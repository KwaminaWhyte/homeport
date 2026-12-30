// The pictures of a film for a filter that the program wrote itself: a renderer of its own, which copies them into a texture or an
// image. This is the other end of its pin: what a decoder is on Windows.
#ifndef KIT_FILM_FEED_H
#define KIT_FILM_FEED_H

#include "film.h"

#include <windows.h>
#include <dshow.h>

#include <memory>
#include <vector>

class FilmFeed {
public:
    // Null when the filter has no free input that takes pictures in a format of ours, or when it has an output too: what it made of
    // the pictures would go nowhere.
    static std::unique_ptr<FilmFeed> to(IBaseFilter *filter, const FilmFacts &facts);
    ~FilmFeed(); // the filter has to be stopped
    IBaseFilter *filter() const { return filter_; }
    bool ready() const; // it is done with one of the pictures it got, so it can have the next
    void picture(const FilmPicture &picture, double from, double to);
    void flush(double from, double to); // the film goes on at another place
    void end();

private:
    FilmFeed() = default;
    bool connect(IPin *pin, const FilmFacts &facts);

    IBaseFilter *filter_ = nullptr;
    IPin *pin_ = nullptr;
    IMemInputPin *input_ = nullptr;
    struct Output *output_ = nullptr;
    struct Memory *memory_ = nullptr;
    VIDEOINFOHEADER format_ = {};
    bool jumped_ = true, delivering_ = false;
};

#endif
