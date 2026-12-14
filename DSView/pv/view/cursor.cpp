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

#include "cursor.h"

#include "ruler.h"
#include "view.h"

#include <QBrush>
#include <QFont>
#include <QPainterPath>
#include <QPen>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <assert.h>
#include <stdio.h>
#include <cmath>
#include "../dsvdef.h"
#include "ruler.h"

namespace pv {
namespace view {

const QColor Cursor::LineColour(32, 74, 135);
const QColor Cursor::FillColour(52, 101, 164);
const QColor Cursor::HighlightColour(83, 130, 186);
const QColor Cursor::TextColour(Qt::white);
const int Cursor::Offset = 1;
const int Cursor::ArrowSize = 10;
const int Cursor::CloseSize = 10;

namespace {

// The labels are shaped like the measurement boxes in the view: rounded
// corners and a 1 pixel edge, filled with the marker's colour, slightly
// see-through.
const double BoxRadius = 4.0;
const int BoxFillAlpha = 205;
// Hovered or dragged: lighter and nearly opaque.
const int ActiveFillAlpha = 245;
const int ActiveLighter = 115;
// The pointer under a label, from its box down to the ruler's bottom edge.
const int PointerHeight = 5;
const double PointerHalfWidth = 5.0;
// Between the number chip, the time and the close box.
const int ItemGap = 4;
// Above and below the text; less than View::LabelPadding, so that the box
// covers less of the time labels above it.
const int VPad = 3;

QColor opaque(QColor c)
{
    c.setAlpha(255);
    return c;
}

QColor blend(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

// The middle of the base of the pointer under a box: above the tip, but on
// the straight part of the box's bottom edge.
double pointer_base_x(const QRectF &box, double radius, double tip_x, double half_width)
{
    const double lo = box.left() + radius + half_width;
    const double hi = box.right() - radius - half_width;
    return (lo <= hi) ? qBound(lo, tip_x, hi) : box.center().x();
}

// A box with a pointer under it whose tip is at (tip_x, tip_y), as one
// outline, so that the edge runs around both.
QPainterPath callout_path(const QRectF &box, double radius,
                          double tip_x, double tip_y, double half_width)
{
    QPainterPath path;
    path.addRoundedRect(box, radius, radius);
    if (tip_y <= box.bottom())
        return path;

    const double base_x = pointer_base_x(box, radius, tip_x, half_width);

    QPainterPath pointer;
    pointer.moveTo(base_x - half_width, box.bottom() - radius);
    pointer.lineTo(base_x - half_width, box.bottom());
    pointer.lineTo(tip_x, tip_y);
    pointer.lineTo(base_x + half_width, box.bottom());
    pointer.lineTo(base_x + half_width, box.bottom() - radius);
    pointer.closeSubpath();
    return path.united(pointer);
}

// The colour a see-through fill shows over back.
QColor seen_over(const QColor &fill, const QColor &back)
{
    return blend(back, opaque(fill), fill.alphaF());
}

// Box r on whole pixels, so that its 1 pixel edge stays sharp.
QRectF edge_rect(const QRect &r)
{
    return QRectF(r).adjusted(0.5, 0.5, -0.5, -0.5);
}

} // namespace

QColor Cursor::text_colour_on(const QColor &fill)
{
    // WCAG relative luminance; above 0.179 black has the higher contrast.
    auto lin = [](double v) {
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    const double l = 0.2126 * lin(fill.redF()) + 0.7152 * lin(fill.greenF())
                   + 0.0722 * lin(fill.blueF());
    return l > 0.179 ? QColor(24, 24, 24) : QColor(Qt::white);
}

Cursor::Cursor(View &view, int order, uint64_t sampleIndex) :
    TimeMarker(view, sampleIndex)
{
   _order = order;
   _label_width = 0;
   _compact_width = 0;
   _compact = false;
}

// The time from the trigger or the capture start, as on the ruler.
QString Cursor::label_text(bool show_samples)
{
    using pv::view::Ruler;

    const int64_t rel_index = (int64_t)_index - (int64_t)_view.time_origin();
    const bool sign = _view.time_from_trigger();
    return show_samples
        ? Ruler::format_samples(rel_index, sign)
        : Ruler::format_real_time(rel_index, _view.session().cur_snap_samplerate(), sign);
}

void Cursor::prepare_label(QPainter &p, bool show_samples)
{
    compute_text_size(p, label_text(show_samples), QString::number(_order), true);
}

QRect Cursor::label_rect(const QRect &rect, bool &visible, bool has_hoff, int pointer)
{
    const double samples_per_pixel = _view.session().cur_snap_samplerate() * _view.scale();
    const double cur_offset = _index / samples_per_pixel;
    if (cur_offset < _view.x_offset() ||
        cur_offset > (_view.x_offset() + _view.width())) {
        visible = false;
        return QRect(-1, -1, 0, 0);
    }
    const int64_t x = _view.index2pixel(_index, has_hoff);

    const int width = _compact ? _compact_width : _label_width;
    const int height = _text_size.height() + VPad * 2;
    const int top = rect.height() - height - Cursor::Offset - pointer;

    // Centred on the marker, but kept inside the ruler, so that a label at
    // either end is read whole: the search marker's at the capture start
    // shows its "-" when the time counts from the trigger. The pointer under
    // the box still points at the marker.
    int left = (int)x - width / 2;
    if (width <= rect.width())
        left = qBound(rect.left(), left, rect.right() + 1 - width);

    visible = true;
    return QRect(left, top, width, height);
}

QRect Cursor::get_label_rect(const QRect &rect, bool &visible, bool has_hoff)
{
    return label_rect(rect, visible, has_hoff, PointerHeight);
}

QRect Cursor::get_close_rect(const QRect &rect)
{
    // A compact label has no room for the close box.
    if (_compact)
        return QRect();
    // At the right end of the box, centred in its height.
    return QRect(rect.right() - View::LabelPadding.width() - CloseSize + 1,
                 rect.top() + (rect.height() - CloseSize) / 2,
                 CloseSize, CloseSize);
}

// The chip at the left end of a label; a compact label is centred on it.
QRectF Cursor::chip_rect(const QRect &label)
{
    const double w = _chip_size.width();
    const double h = _chip_size.height();
    const double top = label.top() + (label.height() - h) / 2.0;
    if (_compact)
        return QRectF(label.left() + (label.width() - w) / 2.0, top, w, h);
    return QRectF(label.left() + View::LabelPadding.width(), top, w, h);
}

void Cursor::paint_box(QPainter &p, const QRect &rect, const QRect &r, double tip_x,
                       const QColor &colour, const QColor &back, bool active,
                       const QString &badge, const QString &text,
                       const QRect &close, bool over_close)
{
    // The box in the marker's colour, with its pointer to the position.
    QColor fill = active ? colour.lighter(ActiveLighter) : colour;
    fill.setAlpha(active ? ActiveFillAlpha : BoxFillAlpha);
    // Black or white, for what the fill looks like over the ruler.
    const QColor ink = text_colour_on(seen_over(fill, back));

    p.setPen(QPen(colour, 1));
    p.setBrush(fill);
    p.drawPath(callout_path(edge_rect(r), BoxRadius,
                            tip_x, rect.bottom() + 0.5, PointerHalfWidth));

    const QFont font = p.font();
    QFont bold = font;
    bold.setBold(true);

    // Compact: only the number.
    if (_compact) {
        p.setFont(bold);
        p.setPen(ink);
        p.drawText(QRectF(r), Qt::AlignCenter, badge);
        p.setFont(font);
        return;
    }

    // The number in a chip of the text colour, so that it stands out.
    const QRectF chip = chip_rect(r);
    const double cr = qMin(chip.width(), chip.height()) / 2.0;
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    p.drawRoundedRect(chip, cr, cr);
    p.setFont(bold);
    p.setPen(colour);
    p.drawText(chip, Qt::AlignCenter, badge);
    p.setFont(font);

    p.setPen(ink);
    p.setBrush(Qt::NoBrush);
    p.drawText(QRectF(chip.right() + ItemGap, r.top(), _text_size.width(), r.height()),
               Qt::AlignCenter, text);

    if (close.isNull())
        return;

    // The close box: a quiet cross that turns into a red button.
    const QRectF c = QRectF(close).adjusted(-1, -1, 1, 1);
    QColor cross(ink);
    if (over_close) {
        QColor ring(ink);
        ring.setAlpha(200);
        p.setPen(QPen(ring, 1));
        p.setBrush(View::Red);
        p.drawRoundedRect(c, 3, 3);
        cross = Qt::white;
    } else {
        cross.setAlpha(170);
    }
    const double in = 3.0;
    p.setPen(QPen(cross, 1.4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(c.left() + in, c.top() + in), QPointF(c.right() - in, c.bottom() - in));
    p.drawLine(QPointF(c.left() + in, c.bottom() - in), QPointF(c.right() - in, c.top() + in));
}

void Cursor::paint_label(QPainter &p, const QRect &rect,
            unsigned int prefix, bool has_hoff, bool show_samples,
            const QColor &fore, const QColor &back)
{
    bool visible;
    (void)prefix;
    (void)fore;

    const QString text = label_text(show_samples);
    const QString number = QString::number(_order);
    compute_text_size(p, text, number, true);
    const QRect r(get_label_rect(rect, visible, has_hoff));
    if (!visible)
        return;

    const QPoint mouse = _view.hover_point();
    const QRect close(get_close_rect(r));
    const bool over_close = close.contains(mouse);
    const bool active = grabbed() || r.contains(mouse);
    const QColor colour = opaque(Ruler::GetColorByCursorOrder(_order));
    const double tip_x = _view.index2pixel(_index, has_hoff) + 0.5;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    paint_box(p, rect, r, tip_x, colour, back, active, number, text, close, over_close);
    p.restore();
}

void Cursor::paint_fix_label(QPainter &p, const QRect &rect,
    unsigned int prefix, QChar label, QColor color, bool has_hoff, bool show_samples,
    const QColor &fore, const QColor &back, int labels_bottom)
{
    using pv::view::Ruler;
    bool visible;
    (void)prefix;
    (void)fore;
    // A box with a time (S) shows it as the ruler counts. A box without one
    // (T) keeps the width it always had, that of the time from the capture
    // start.
    const QString text = has_hoff ? label_text(show_samples)
        : show_samples
        ? Ruler::format_samples(_index)
        : Ruler::format_real_time(_index, _view.session().cur_snap_samplerate());
    const double tip_x = _view.index2pixel(_index, has_hoff) + 0.5;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    if (has_hoff) {
        // With its time: a box like a cursor's, without the close box.
        compute_text_size(p, text, QString(label), false);
        const QRect r(label_rect(rect, visible, has_hoff, PointerHeight));
        if (!visible) {
            p.restore();
            return;
        }

        paint_box(p, rect, r, tip_x, opaque(color), back, false,
                  QString(label), text, QRect(), false);
        p.restore();
        return;
    }

    // No time in the box: only a thin band of it is needed above the arrow,
    // which carries the label.
    compute_text_size(p, text, QString(), false);
    QRect r(label_rect(rect, visible, has_hoff, ArrowSize));
    if (!visible) {
        p.restore();
        return;
    }

    // Start it below the time labels, keeping at least 3 pixel rows.
    if (labels_bottom >= 0)
        r.setTop(qMin(qMax(r.top(), labels_bottom + 2), r.bottom() - 2));

    const QRectF band = edge_rect(r);
    const double radius = qMin(BoxRadius, band.height() / 2.0);
    p.setPen(QPen(opaque(color).darker(115), 1));
    p.setBrush(color);
    p.drawPath(callout_path(band, radius, tip_x, rect.bottom() + 0.5, ArrowSize));

    QFont font = p.font();
    font.setBold(true);
    p.setFont(font);
    p.setPen(Qt::white);
    // The letter in the middle of the arrow, which leans towards the marker
    // where the band is kept inside the ruler.
    const double base_x = pointer_base_x(band, radius, tip_x, ArrowSize);
    const int letter_x = (int)floor((2 * base_x + tip_x) / 3);
    const QRect arrowRect = QRect(letter_x - r.width() / 2, r.bottom(), r.width(), ArrowSize);
    p.drawText(arrowRect, Qt::AlignCenter | Qt::AlignVCenter, label);
    p.restore();
}

// Measures the text actually drawn, so the label always fits it.
void Cursor::compute_text_size(QPainter &p, const QString &text,
                               const QString &badge, bool closable)
{
    _text_size = p.boundingRect(QRect(), 0, text).size();

    const int pad = View::LabelPadding.width();
    if (badge.isEmpty()) {
        _chip_size = QSize(0, 0);
        _label_width = _text_size.width() + pad * 2;
        _compact_width = _label_width;
        return;
    }

    // The chip is as tall as a line of text, and round for one digit.
    QFont font = p.font();
    font.setBold(true);
    p.save();
    p.setFont(font);
    const int badge_width = p.boundingRect(QRect(), 0, badge).width();
    p.restore();
    const int chip_h = _text_size.height();
    _chip_size = QSize(qMax(chip_h, badge_width + 8), chip_h);

    _label_width = pad + _chip_size.width() + ItemGap + _text_size.width()
                 + (closable ? ItemGap + CloseSize : 0) + pad;
    // A compact label is the chip with the same margin all round.
    _compact_width = _chip_size.width() + pad * 2;
}
 
} // namespace view
} // namespace pv
