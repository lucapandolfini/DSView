/*
 * This file is part of the DSView project.
 * DSView is based on PulseView.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
 * Copyright (C) 2013 DreamSourceLab <support@dreamsourcelab.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
 */


#ifndef DSVIEW_PV_VIEW_CURSOR_H
#define DSVIEW_PV_VIEW_CURSOR_H

#include "timemarker.h"

#include <QSizeF>
#include <QString>

class QPainter;

namespace pv {
namespace view {

//created by View
class Cursor : public TimeMarker
{
	Q_OBJECT

public:
	static const QColor LineColour;
	static const QColor FillColour;
	static const QColor HighlightColour;
	static const QColor TextColour;
	static const int Offset;
	static const int ArrowSize;
    static const int CloseSize;

    /**
     * Black or white, whichever reads better on the given fill.
     */
    static QColor text_colour_on(const QColor &fill);

public:
	/**
	 * Constructor.
	 * @param view A reference to the view that owns this cursor pair.
	 * @param time The time to set the flag to.
	 * @param other A reference to the other cursor.
	 */
    Cursor(View &view, int order, uint64_t sampleIndex);


public:
	/**
	 * Gets the marker label rectangle.
	 * @param rect The rectangle of the ruler client area.
	 * @return Returns the label rectangle.
	 */
    QRect get_label_rect(const QRect &rect, bool &visible, bool has_hoff = true);

    QRect get_close_rect(const QRect &rect);

	/**
	 * Paints the cursor's label to the ruler, shaped like the measurement
	 * boxes: a rounded box filled with the cursor's colour, slightly
	 * see-through, pointing at the cursor, with its number in a chip.
	 * @param p The painter to draw with.
	 * @param rect The rectangle of the ruler client area.
	 * @param prefix The index of the SI prefix to use.
	 * @param fore, back The ruler's text and background colours.
	 */
    void paint_label(QPainter &p, const QRect &rect,
        unsigned int prefix, bool has_hoff, bool show_samples,
        const QColor &fore, const QColor &back);

    /**
     * Paints a marker such as the trigger 'T' on the ruler. A marker without
     * a time in its box (has_hoff false) keeps its box below labels_bottom,
     * the lowest pixel row of the ruler's time labels, so that it does not
     * cover them. -1: no limit.
     */
    void paint_fix_label(QPainter &p, const QRect &rect,
        unsigned int prefix, QChar label, QColor color, bool has_hoff, bool show_samples,
        const QColor &fore, const QColor &back, int labels_bottom = -1);

    /**
     * Measures the label for get_label_rect(). Call before laying out labels.
     */
    void prepare_label(QPainter &p, bool show_samples);

    /**
     * A compact label shows only the cursor number. The ruler uses it where
     * labels of nearby cursors would overlap.
     */
    inline void set_label_compact(bool compact){
        _compact = compact;
    }
    inline bool label_compact(){
        return _compact;
    }

public: 
	inline uint64_t get_key(){
		return (uint64_t)this;
	}
 
	inline uint64_t get_index(){
		return _index;
	}

private:
    /**
     * Measures the label: the text, the chip holding badge (none if empty)
     * and, if closable, the close box.
     */
	void compute_text_size(QPainter &p, const QString &text,
        const QString &badge, bool closable);
    QString label_text(bool show_samples);
    QRect label_rect(const QRect &rect, bool &visible, bool has_hoff, int pointer);
    QRectF chip_rect(const QRect &label);
    /**
     * Paints label box r with its pointer, the chip holding badge, the text
     * and, unless close is null, the close box.
     */
    void paint_box(QPainter &p, const QRect &rect, const QRect &r, double tip_x,
        const QColor &colour, const QColor &back, bool active,
        const QString &badge, const QString &text,
        const QRect &close, bool over_close);

private:
	QSizeF 		_text_size;
    QSize       _chip_size;
    int         _label_width;
    int         _compact_width;
    bool        _compact;
};

} // namespace view
} // namespace pv

#endif // DSVIEW_PV_VIEW_CURSOR_H
